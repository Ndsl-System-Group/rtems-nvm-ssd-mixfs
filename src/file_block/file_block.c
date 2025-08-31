#include <inttypes.h>
#include <errno.h>
#include <rtems/error.h>

#include"file_block.h"
#include "node/inode.h"
#include"NvmAllocator.h"
#include"ssd_free_block_manager/ssd_free_block_manager.h"
#include "lbn_pbn_mapper/lbn_pbn_mapper.h"

/**
 * 给出 绝对位置 计算 块号和块内偏移
 *
 * @param[in] fs 
 * @param[in] pos is the position as an absolute offset from the start.
 * @param[out] bpos is a pointer to the block position to fill in.
 */
void mixfs_file_block_get_bpos (MixFsInfo*  fs,
                                off_t             pos,
                                mixfs_file_block_pos* bpos)
{
    bpos->bno  = pos / 4096;//TODO
    bpos->boff = pos % 4096;
}

/**
 * 给出 块位置 计算 绝对位置.
 *
 * @param[in] fs
 * @param[out] bpos is a pointer to the block position to fill in.
 *
 * @retval offset The absolute offset.
 */
off_t mixfs_file_block_get_pos (MixFsInfo* fs,
                                mixfs_file_block_pos* bpos)
{
    return (bpos->bno * 4096) + bpos->boff;//TODO
}



void mixfs_file_block_get_block_size (MixFsInfo*  fs,
                                      off_t           pos,
                                      mixfs_file_block_size*   size)
{
  if (pos == 0)
    mixfs_file_block_set_size_zero (size);
  else
  {
    size->count  = pos / 4096 + 1;//TODO
    size->offset = pos % 4096;
  }
}

off_t mixfs_file_block_get_size (MixFsInfo* fs,
                                 mixfs_file_block_size*  size)
{
  uint32_t offset;
  off_t block_size;
  if (size->count == 0)
    return 0;
  if (size->offset == 0)
    offset = 4096;//TODO
  else
    offset = size->offset;
  block_size = 4096;
  return (((off_t) (size->count - 1)) * block_size) + offset;
}


int mixfs_file_block_map_open (MixFsInfo*  fs,
                               mixfs_ino             ino,
                               mixfs_file_block_map* map)
{
  map->ino = -1;
  map->dirty = false;
//   mixfs_file_block_set_size_zero (&map->size);
  mixfs_file_block_set_bpos_zero (&map->bpos);

  /*
   * 从 inode 中提取块和块计数数据
   */
  map->ino = ino;
//   mixfs_finode_t* cur_finode = MIXFS_GET_FINODE_PTR(map->ino);
//   map->size.count = cur_finode->inode_head.block_count;
//   map->size.offset = cur_finode->inode_head.block_offset;

  return 0;
}


int mixfs_file_block_map_close (MixFsInfo* fs,
                                mixfs_file_block_map* map)
{
  int rc = 0;
//   if (map->dirty&&map->ino>=0)//TODO
//   {

//     mixfs_finode_t* cur_finode = MIXFS_GET_FINODE_PTR(map->ino);
//     cur_finode->inode_head.block_count = map->size.count;
//     cur_finode->inode_head.block_offset = map->size.offset;
//     //mixfs_file_inode_set_block_count (map->ino, map->size.count);
//     //mixfs_file_inode_set_block_offset (map->ino, map->size.offset);

//     map->dirty = false;
//   }

  map->ino = -1;
  map->dirty = false;

  return rc;
}


int mixfs_file_block_map_find (MixFsInfo*     fs,
                               mixfs_file_block_map*    map,
                               mixfs_file_block_pos*    bpos,
                               mixfs_file_block_no*     block)
{
  int rc = 0;

  *block = 0;

//   if (mixfs_file_block_pos_block_past_end (bpos, &map->size))
//     return ENXIO;
  mixfs_inode_head_t* head = mixfs_file_block_map_get_inode_head(map);
  mixfs_file_block_size temp_size = {.count = head->block_count, .offset = head->block_offset};
  if (mixfs_file_block_pos_block_past_end (bpos, &temp_size))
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
    mixfs_finode_t* cur_finode = MIXFS_GET_FINODE_PTR(map->ino);//TODO
    if( bpos->bno < FIRST_FINODE_TABLE_SIZE)
    {
        *block = cur_finode->data.mapping_table[bpos->bno];
    }
    else
    {
        uint32_t index = (bpos->bno - FIRST_FINODE_TABLE_SIZE) / FINODE_TABLE_SIZE;
        mixfs_finode_b* cur = cur_finode->next;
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

    mixfs_finode_t* finode_head = MIXFS_GET_FINODE_PTR(map->ino);
    if (finode_head == NULL) {
        return EINVAL; // 无效的inode号
    }

    // 获取 inode_head 的指针，方便后续直接修改
    mixfs_inode_head_t* inode_head = &finode_head->inode_head;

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

        // // 1. 调用新的 LBA 分配函数, 注意修改allocated_ssd_block！！
        // int rc = LbnPbnMap_AllocateNewlbn(fs, &new_lbn);
        // if (rc != 0) {
        //     // 如果中途分配失败，文件将处于部分增长状态
        //     return rc;
        // }

        // 如果是本次调用的第一个块，则记录其块号
        if (i == 0 && new_block) {
            *new_block = (mixfs_file_block_no)allocated_ssd_block;
        }

        //uint32_t current_lbn = map->size.count;
        // 使用 inode 中的 block_count 作为当前的逻辑块号
        uint32_t current_lba = inode_head->block_count;

        // 2. 将新的SSD块号存入inode映射表
        if (current_lba < FIRST_FINODE_TABLE_SIZE) {
            // 情况 A: 映射信息存储在主finode节点中
            finode_head->data.mapping_table[current_lba] = (mixfs_file_block_no)allocated_ssd_block;
        } else {
            // 情况 B: 映射信息存储在finode_b扩展节点中
            uint32_t remaining_lba = current_lba - FIRST_FINODE_TABLE_SIZE;
            uint32_t table_idx = remaining_lba % FINODE_TABLE_SIZE;

            // 如果当前扩展节点的映射表已满 (table_idx为0表示需要新的扩展节点)
            if (table_idx == 0) {
                mixfs_finode_b* new_b_node = (mixfs_finode_b*)nvm_malloc(sizeof(mixfs_finode_b));
                if (new_b_node == NULL) {
                    // nvm内存分配失败，必须释放刚刚分配的SSD块以防泄漏
                    FreeSsdBlock(fs->ssd_free_block_manager, allocated_ssd_block, 1);
                    // nvm 内存分配失败，必须释放刚刚分配的 LBA (及其关联的 PBN) //TODO
                    // LbaPbnMap_DeallocateLba(fs, new_lba);
                    return ENOMEM;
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
                // LbaPbnMap_DeallocateLba(fs, new_lba);
                FreeSsdBlock(fs->ssd_free_block_manager, allocated_ssd_block, 1);
                return EIO; // 返回一个IO错误表示内部状态不一致
            }

            // 将SSD块号写入当前尾部节点的映射表
            tail_b_node->mapping_table[table_idx] = (mixfs_file_block_no)allocated_ssd_block;
        }

        // 3. 更新文件元数据
        //map->size.count++;
        // 3. 立即更新 inode 和 map 中的元数据
        inode_head->block_count++;
    }

    // // 文件大小的末尾在最后一个块的边界上，因此块内偏移为0
    // map->size.offset = 0;
    // // 标记map为脏，以便后续写回
    map->dirty = true;
    // 4. 更新 inode 和 map 的块内偏移
    inode_head->block_offset = 0;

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

    mixfs_finode_t* finode_head = MIXFS_GET_FINODE_PTR(map->ino);
    if (finode_head == NULL) {
        return EINVAL;
    }

    // 获取 inode_head 的指针，方便后续直接修改
    mixfs_inode_head_t* inode_head = &finode_head->inode_head;

    //size_t blocks_to_free = (blocks > map->size.count) ? map->size.count : blocks;
    // 使用 inode 中的 block_count 进行计算
    size_t blocks_to_free = (blocks > inode_head->block_count) ? inode_head->block_count : blocks;

    if (blocks_to_free == 0) {
        return 0; // 如果文件已为空，则无事可做
    }

    // 2. 从文件末尾释放SSD块
    for (size_t i = 0; i < blocks_to_free; ++i) {
        uint32_t lba_to_free = inode_head->block_count - 1;
        uint32_t lbn_to_free = 0;

        // 查找逻辑块号 (LBN) 对应的物理块号 (PBN)
        if (lba_to_free < FIRST_FINODE_TABLE_SIZE) {
            // 块在主inode结构中
            lbn_to_free = finode_head->data.mapping_table[lba_to_free];
            finode_head->data.mapping_table[lba_to_free] = 0; // 清除条目
        } else {
            // 块在扩展节点 (mixfs_finode_b) 中
            uint32_t b_node_lba = lba_to_free - FIRST_FINODE_TABLE_SIZE;
            uint32_t b_node_chain_index = b_node_lba / FINODE_TABLE_SIZE;
            uint32_t table_index = b_node_lba % FINODE_TABLE_SIZE;

            mixfs_finode_b* current_b_node = finode_head->next;
            for (uint32_t j = 0; j < b_node_chain_index; ++j) {
                if (current_b_node == NULL) {
                    // 不一致：本应找到一个b_node，但链太短。
                    // 这表明文件已损坏。我们更新map的计数为已释放的数量
                    // 并返回一个错误。
                    printf("链太短!!!文件node损坏");
                    //map->size.count -= i;
                    map->dirty = true;
                    return EIO; 
                }
                current_b_node = current_b_node->next;
            }

            if (current_b_node != NULL) {
                lbn_to_free = current_b_node->mapping_table[table_index];
                current_b_node->mapping_table[table_index] = 0; // 清除条目
            } else {
                // 与上述类似的不一致性
                printf("链太短!!!文件node损坏");
                //map->size.count -= i;
                map->dirty = true;
                return EIO;
            }
        }
        
        // 如果物理块号有效，则释放实际的SSD块
        if (lbn_to_free > 0) {
            FreeSsdBlock(fs->ssd_free_block_manager, lbn_to_free, 1);
            //LbnPbnMap_DeallocateLbn(fs, lbn_to_free);
        }

        inode_head->block_count--;
    }

    //uint32_t new_block_count = map->size.count - blocks_to_free;
    // 使用 inode 中的 block_count 计算需要保留的扩展节点
    uint32_t new_block_count = inode_head->block_count;

    // 3. 释放不再需要的 mixfs_finode_b 节点
    uint32_t needed_b_nodes = 0;
    if (new_block_count > FIRST_FINODE_TABLE_SIZE) {
        uint32_t rem_lba_count = new_block_count - FIRST_FINODE_TABLE_SIZE;
        needed_b_nodes = (rem_lba_count - 1) / FINODE_TABLE_SIZE + 1;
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
                return EIO; 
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

    // 4. 更新 map 和 inode 的状态
    inode_head->block_offset = 0;


    // // 4. 更新map状态
    // map->size.count = new_block_count;
    // map->size.offset = 0; // 假定文件被截断到块边界
    map->dirty = true;
    
    // 重置map中缓存的块位置，因为它现在可能无效
    mixfs_file_block_set_bpos_zero(&map->bpos);

    return 0; // 成功
}



int mixfs_file_block_map_free_all (MixFsInfo*   fs,
                                  mixfs_file_block_map*   map)
{
  if (map == NULL) {
        return EINVAL;
    }

  return mixfs_file_block_map_shrink(fs, map, mixfs_file_block_map_count(map));
}                                  