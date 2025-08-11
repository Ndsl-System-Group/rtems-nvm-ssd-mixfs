#include <inttypes.h>

#include"file_block.h"
#include"node/inode.h"
#include"ssd_free_block_manager/ssd_free_block_manager.h"

// /**
//  * 给出 绝对位置 计算 块号和块内偏移
//  *
//  * @param[in] fs 
//  * @param[in] pos is the position as an absolute offset from the start.
//  * @param[out] bpos is a pointer to the block position to fill in.
//  */
// void mixfs_file_block_get_bpos (MixFsInfo*  fs,
//                                 mixfs_pos             pos,
//                                 mixfs_file_block_pos* bpos)
// {
//     bpos->bno  = pos / rtems_rfs_fs_block_size (fs);//TODO
//     bpos->boff = pos % rtems_rfs_fs_block_size (fs);
// }

// /**
//  * 给出 块位置 计算 绝对位置.
//  *
//  * @param[in] fs
//  * @param[out] bpos is a pointer to the block position to fill in.
//  *
//  * @retval offset The absolute offset.
//  */
// mixfs_pos mixfs_file_block_get_pos (MixFsInfo* fs,
//                                     mixfs_file_block_pos* bpos)
// {
//     return (bpos->bno * rtems_rfs_fs_block_size (fs)) + bpos->boff;//TODO
// }

int mixfs_file_block_map_open (MixFsInfo*  fs,
                              mixfs_ino             ino,
                              mixfs_file_block_map* map)
{
  int b;

  map->ino = -1;
  map->dirty = false;
  mixfs_file_block_set_size_zero (&map->size);
  mixfs_file_block_set_bpos_zero (&map->bpos);

  /*
   * 从 inode 中提取块和块计数数据
   */
  map->ino = ino;
  map->size.count = mixfs_file_inode_get_block_count (ino);
  map->size.offset = mixfs_file_inode_get_block_offset (ino);

  return 0;
}


int mixfs_file_block_map_close (MixFsInfo* fs,
                               mixfs_file_block_map* map)
{
  int rc = 0;
  if (map->dirty&&map->ino!=-1)
  {
    int b;

    mixfs_file_inode_set_block_count (map->ino, map->size.count);
    mixfs_file_inode_set_block_offset (map->ino, map->size.offset);

    map->dirty = false;
  }

  map->ino = -1;

  return rc;
}


int mixfs_file_block_map_find (MixFsInfo*     fs,
                               mixfs_file_block_map*    map,
                               mixfs_file_block_pos*    bpos,
                               mixfs_file_block_no*     block)
{
  int rc = 0;

  *block = 0;

  if (mixfs_file_block_pos_block_past_end (bpos, &map->size))
    return ENXIO;

  /*
   * 如果块位置相同，且我们已经找到该块，直接返回它即可,不去NVM查找
   */
  if ((bpos->bno == map->bpos.bno) && (map->bpos.block != 0))
  {
    *block = map->bpos.block;
  }
  else
  {
    mixfs_finode_t* cur_finode = mixfs_file_get_finode(map->ino);//TODO
    if( bpos->bno <= FIRST_FINODE_TABLE_SIZE)
    {
        *block = cur_finode->data.mapping_table[bpos->bno];
    }
    else
    {
        uint32_t index = (bpos->bno - FIRST_FINODE_TABLE_SIZE) / FINODE_TABLE_SIZE;
        mixfs_finode_b* cur = cur_finode->next;
        index--;
        while(index > 0){
            cur = cur->next;
            index--;
        }
        *block = cur->mapping_table[(bpos->bno - FIRST_FINODE_TABLE_SIZE) % FINODE_TABLE_SIZE];
    }
  }

  if (rc == 0)//缓存一下找到的位置及对应SSD块
  {
    mixfs_file_block_copy_bpos (&map->bpos, bpos);
    map->bpos.block = *block;
  }

  return rc;
}


int mixfs_file_block_map_grow (MixFsInfo*   fs,
                               mixfs_file_block_map*  map,
                               size_t                 blocks,
                               mixfs_file_block_no*   new_block)
{
    if (blocks == 0) {
        return 0;
    }

    mixfs_finode_t* finode_head = mixfs_file_get_finode(map->ino);
    if (finode_head == NULL) {
        return -EINVAL; // 无效的inode号
    }

    if (new_block) {
        *new_block = 0; // 初始化输出参数
    }

    // 找到inode链表的尾部节点
    mixfs_finode_b* tail_b_node = finode_head->next;
    if (tail_b_node != NULL) {
        while (tail_b_node->next != NULL) {
            tail_b_node = tail_b_node->next;
        }
    }

    // 循环添加指定数量的块
    for (size_t i = 0; i < blocks; ++i) 
    {
        int allocated_ssd_block;

        // 1. 从SSD分配一个新的物理块
        allocated_ssd_block = AllocSsdBlock(fs->ssd_free_block_manager, 1);
        if (allocated_ssd_block < 0) {
            printf("AllocSsdBlock fail in mixfs_file_block_map_grow()\n");
            // 如果中途分配失败，文件将处于部分增长状态，直接返回错误码
            return allocated_ssd_block;
        }

        // 如果是本次调用的第一个块，则记录其块号
        if (i == 0 && new_block) {
            *new_block = (mixfs_file_block_no)allocated_ssd_block;
        }

        uint32_t current_lbn = map->size.count;

        // 2. 将新的SSD块号存入inode映射表
        if (current_lbn < FIRST_FINODE_TABLE_SIZE) {
            // 情况 A: 映射信息存储在主finode节点中
            finode_head->data.mapping_table[current_lbn] = (mixfs_file_block_no)allocated_ssd_block;
        } else {
            // 情况 B: 映射信息存储在finode_b扩展节点中
            uint32_t remaining_lbn = current_lbn - FIRST_FINODE_TABLE_SIZE;
            uint32_t table_idx = remaining_lbn % FINODE_TABLE_SIZE;

            // 如果当前扩展节点的映射表已满 (table_idx为0表示需要新的扩展节点)
            if (table_idx == 0) {
                mixfs_finode_b* new_b_node = (mixfs_finode_b*)nvm_malloc(sizeof(mixfs_finode_b));
                if (new_b_node == NULL) {
                    // nvm内存分配失败，必须释放刚刚分配的SSD块以防泄漏
                    FreeSsdBlock(fs->ssd_free_block_manager, allocated_ssd_block, 1);
                    return -ENOMEM;
                }
                new_b_node->next = NULL;

                // 将新节点链接到链表末尾
                if (tail_b_node == NULL) {
                    // 这是第一个扩展节点
                    finode_head->next = new_b_node;
                } else {
                    tail_b_node->next = new_b_node;
                }
                // 更新尾部指针
                tail_b_node = new_b_node;
            }
            
            if (tail_b_node == NULL) {
                // 逻辑错误：如果需要扩展节点，此时尾节点不应为空
                FreeSsdBlock(fs->ssd_free_block_manager, allocated_ssd_block, 1);
                return -EIO; // 返回一个IO错误表示内部状态不一致
            }

            // 将SSD块号写入当前尾部节点的映射表
            tail_b_node->mapping_table[table_idx] = (mixfs_file_block_no)allocated_ssd_block;
        }

        // 3. 更新文件元数据
        map->size.count++;
    }

    // 文件大小的末尾在最后一个块的边界上，因此块内偏移为0
    map->size.offset = 0;
    // 标记map为脏，以便后续写回
    map->dirty = true;

    return 0; // 成功
}


int mixfs_file_block_map_shrink (MixFsInfo*   fs,
                                mixfs_file_block_map*   map,
                                size_t                  blocks)
{
  // 1. 处理边界情况并进行设置
    if (blocks == 0) {
        return 0;
    }

    mixfs_finode_t* finode_head = mixfs_file_get_finode(map->ino);
    if (finode_head == NULL) {
        return EINVAL;
    }

    size_t blocks_to_free = (blocks > map->size.count) ? map->size.count : blocks;
    if (blocks_to_free == 0) {
        return 0; // 如果文件已为空，则无事可做
    }

    // 2. 从文件末尾释放SSD块
    for (size_t i = 0; i < blocks_to_free; ++i) {
        uint32_t lbn_to_free = map->size.count - 1 - i;
        uint32_t pbn_to_free = 0;

        // 查找逻辑块号 (LBN) 对应的物理块号 (PBN)
        if (lbn_to_free < FIRST_FINODE_TABLE_SIZE) {
            // 块在主inode结构中
            pbn_to_free = finode_head->data.mapping_table[lbn_to_free];
            finode_head->data.mapping_table[lbn_to_free] = 0; // 清除条目
        } else {
            // 块在扩展节点 (mixfs_finode_b) 中
            uint32_t b_node_lbn = lbn_to_free - FIRST_FINODE_TABLE_SIZE;
            uint32_t b_node_chain_index = b_node_lbn / FINODE_TABLE_SIZE;
            uint32_t table_index = b_node_lbn % FINODE_TABLE_SIZE;

            mixfs_finode_b* current_b_node = finode_head->next;
            for (uint32_t j = 0; j < b_node_chain_index; ++j) {
                if (current_b_node == NULL) {
                    // 不一致：本应找到一个b_node，但链太短。
                    // 这表明文件已损坏。我们更新map的计数为已释放的数量
                    // 并返回一个错误。
                    printf("链太短!!!文件node损坏");
                    map->size.count -= i;
                    map->dirty = true;
                    return -EIO; 
                }
                current_b_node = current_b_node->next;
            }

            if (current_b_node != NULL) {
                pbn_to_free = current_b_node->mapping_table[table_index];
                current_b_node->mapping_table[table_index] = 0; // 清除条目
            } else {
                // 与上述类似的不一致性
                printf("链太短!!!文件node损坏");
                map->size.count -= i;
                map->dirty = true;
                return -EIO;
            }
        }
        
        // 如果物理块号有效，则释放实际的SSD块
        if (pbn_to_free > 0) {
            FreeSsdBlock(fs->ssd_free_block_manager, pbn_to_free, 1);
        }
    }

    uint32_t new_block_count = map->size.count - blocks_to_free;

    // 3. 释放不再需要的 mixfs_finode_b 节点
    uint32_t needed_b_nodes = 0;
    if (new_block_count > FIRST_FINODE_TABLE_SIZE) {
        uint32_t rem_lbn_count = new_block_count - FIRST_FINODE_TABLE_SIZE;
        needed_b_nodes = (rem_lbn_count - 1) / FINODE_TABLE_SIZE + 1;
    }
    
    // 找到要保留的最后一个节点
    mixfs_finode_b* last_node_to_keep = NULL;
    if (needed_b_nodes > 0) {
        last_node_to_keep = finode_head->next;
        // 遍历到第 (needed_b_nodes - 1) 个节点 (0-indexed)
        for (uint32_t i = 1; i < needed_b_nodes; ++i) {
            if (last_node_to_keep == NULL) {
                // 数据不一致，不应发生，为防止崩溃，直接跳出
                printf("链太短!!!文件node损坏");
                return -EIO; 
            }
            last_node_to_keep = last_node_to_keep->next;
        }
    }
    
    // 确定要释放的链表的起点
    mixfs_finode_b* chain_to_free = NULL;
    if (last_node_to_keep == NULL) {
        // 所有扩展节点都需要被释放
        chain_to_free = finode_head->next;
        finode_head->next = NULL;
    } else {
        // 释放最后一个保留节点之后的所有节点
        chain_to_free = last_node_to_keep->next;
        last_node_to_keep->next = NULL;
    }
    
    // 释放链表
    while (chain_to_free != NULL) {
        mixfs_finode_b* next = chain_to_free->next;
        nvm_free(chain_to_free);
        chain_to_free = next;
    }

    // 4. 更新map状态
    map->size.count = new_block_count;
    map->size.offset = 0; // 假定文件被截断到块边界
    map->dirty = true;
    
    // 重置map中缓存的块位置，因为它现在可能无效
    mixfs_file_block_set_bpos_zero(&map->bpos);

    return 0; // 成功
}



int mixfs_file_block_map_free_all (MixFsInfo*   fs,
                                  mixfs_file_block_map*   map)
{
  if (map == NULL) {
        return -EINVAL;
    }

  return mixfs_file_block_map_shrink(fs, map, map->size.count);
}                                  