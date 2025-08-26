#ifndef MIXFS_FILE_BLOCK_H
#define MIXFS_FILE_BLOCK_H

// 一个inode的所有文件块管理，主要是文件逻辑块号到存储设备上块号的映射管理

#include "file_block/file_block_pos.h"
#include "mixfs/mixfs_info.h"

typedef struct mixfs_file_block_map {
  bool dirty;

  mixfs_ino ino;  // 注意ino合法问题

  /**
   * 所映射的文件大小，直接从node中读，弃用
   */
  // mixfs_file_block_size size;

  /**
   * 当前block_map指向的文件偏移
   * 块映射位置用于在查找操作时导航映射结构。当调用 find
   * 函数时，它指向的是文件或目录中的某个位置，这个位置由块编号和偏移量共同组成。
   * 对于查找操作，查找范围小于一个块的大小，也可能会跨越块的边界。因此，块映射必须保存包含偏移量的位置信息，才能保证查找操作正常进行。
   */
  mixfs_file_block_pos bpos;

} mixfs_file_block_map;

/**
 * Is the map dirty ?
 */
#define mixfs_file_block_map_is_dirty(_m) ((_m)->dirty)

// /**
//  * Return the map's size element.
//  */
// #define mixfs_file_block_map_size(_m) (&((_m)->size))

// /**
//  * Return the block count in the map.
//  */
// #define mixfs_file_block_map_count(_m) ((_m)->size.count)

// /**
//  * Return the size offset for the map.
//  */
// #define mixfs_file_block_map_size_offset(_m) ((_m)->size.offset)

// /**
//  * Are we at the last block in the map ?
//  */
// #define mixfs_file_block_map_last(_m) \
//   mixfs_file_block_pos_last_block (&(_m)->bpos, &(_m)->size)

// /**
//  * Is the position past the end of the block ?
//  */
// #define mixfs_file_block_map_past_end(_m, _p) \
//   mixfs_file_block_pos_past_end (_p, &(_m)->size)

// /**
//  * Set the size offset for the map. The map is tagged as dirty.
//  */
// static inline void
// mixfs_file_block_map_set_size_offset (mixfs_file_block_map* map,
//                                       mixfs_file_block_off  offset)
// {
//   map->size.offset = offset;
//   map->dirty = true;
// }

// /**
//  * Set the map's size. The map is tagged as dirty.
//  */
// static inline void
// mixfs_file_block_map_set_size (mixfs_file_block_map*  map,
//                                mixfs_file_block_size* size)
// {
//   mixfs_file_block_copy_size (&map->size, size);
//   map->dirty = true;
// }

/**
 * @brief (辅助函数) 从 map 获取 inode 头指针。
 */
static inline mixfs_inode_head_t* mixfs_file_block_map_get_inode_head(
    const mixfs_file_block_map* m) {
  if ((intptr_t)m->ino < 0) return NULL;  // 防御无效 ino
  return &(MIXFS_GET_FINODE_PTR(m->ino)->inode_head);
}

/**
 * @brief (已修改) 获取 map 对应的文件块数，直接从 inode 读取。
 */
#define mixfs_file_block_map_count(_m) \
  (mixfs_file_block_map_get_inode_head(_m)->block_count)

/**
 * @brief (已修改) 获取 map 对应的最后一个块的偏移，直接从 inode 读取。
 */
#define mixfs_file_block_map_size_offset(_m) \
  (mixfs_file_block_map_get_inode_head(_m)->block_offset)

/**
 * @brief (已修改) 判断 bpos 是否在 map 的最后一个块中。
 * @note 内部动态构建一个临时的 size 结构体进行比较。
 */
#define mixfs_file_block_map_last(_m)                                    \
  ({                                                                     \
    mixfs_inode_head_t* _head = mixfs_file_block_map_get_inode_head(_m); \
    mixfs_file_block_size _temp_size = {.count = _head->block_count,     \
                                        .offset = _head->block_offset};  \
    mixfs_file_block_pos_last_block(&(_m)->bpos, &_temp_size);           \
  })

/**
 * @brief (已修改) 判断位置 _p 是否超出了 map 的文件末尾。
 * @note 内部动态构建一个临时的 size 结构体进行比较。
 */
#define mixfs_file_block_map_past_end(_m, _p)                            \
  ({                                                                     \
    mixfs_inode_head_t* _head = mixfs_file_block_map_get_inode_head(_m); \
    mixfs_file_block_size _temp_size = {.count = _head->block_count,     \
                                        .offset = _head->block_offset};  \
    mixfs_file_block_pos_past_end(_p, &_temp_size);                      \
  })

/**
 * @brief (已修改) 设置 map 对应的最后一个块的偏移，直接写入 inode。
 */
static inline void mixfs_file_block_map_set_size_offset(
    mixfs_file_block_map* map, mixfs_file_block_off offset) {
  mixfs_inode_head_t* head = mixfs_file_block_map_get_inode_head(map);
  if (head) {
    head->block_offset = offset;
    // 更新 ctime 因为元数据被修改
    // mixfs_node_set_ctime(head); // 假设有此函数
  }
  map->dirty = true;
}

static inline void mixfs_file_block_map_set_size(mixfs_file_block_map* map,
                                                 mixfs_file_block_size* size) {
  mixfs_inode_head_t* head = mixfs_file_block_map_get_inode_head(map);
  if (head) {
    head->block_offset = size->offset;
    head->block_count = size->count;
    // 更新 ctime 因为元数据被修改
    // mixfs_node_set_ctime(head); // 假设有此函数
  }
  map->dirty = true;
}

/**
 * 打开（初始化）一个块映射, 将 inode 中的块映射数据复制到该映射中.
 * 块映射位置被设置为起始处，因此偏移量为 0 的查找将返回第一个块。
 * 修改后已无用
 *
 * @param[in] fs
 * @param[in] ino inode号
 * @param[in] map is a pointer to the map that is opened.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_open(MixFsInfo* fs, mixfs_ino ino,
                              mixfs_file_block_map* map);

/**
 *
 * @param[in] fs
 * @param[in] map is a pointer to the map that is opened.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_close(MixFsInfo* fs, mixfs_file_block_map* map);

/**
 * 从提供的位置中查找映射中的 物理块编号
 *
 * @param[in] fs
 * @param[in] map
 * @param[in] bpos 指向 要查找的块位置
 * @param[out] block 位置对应的块
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_find(MixFsInfo* fs, mixfs_file_block_map* map,
                              mixfs_file_block_pos* bpos,
                              mixfs_file_block_no* block);

/**
 * 按照指定的块数量扩展块映射，即扩展该map对应的inode包含的文件块
 *
 * @param[in] fs
 * @param[in] map
 * @param[in] blocks 是要扩展的块数量
 * @param[out] new_block 包含新增部分的首个块号
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_grow(MixFsInfo* fs, mixfs_file_block_map* map,
                              size_t blocks, mixfs_file_block_no* new_block);

/**
 * 按照指定的块数量缩减块映射
 *
 * @param[in] fs
 * @param[in] map
 * @param[in] blocks
 * 是要缩减的块数量。如果该数量超过映射当前的块数，则映射会被清空
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_shrink(MixFsInfo* fs, mixfs_file_block_map* map,
                                size_t blocks);

/**
 * 释放映射中的所有块
 *
 * @param[in] fs
 * @param[in] map
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_free_all(MixFsInfo* fs, mixfs_file_block_map* map);

#endif