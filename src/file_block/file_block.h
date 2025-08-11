#ifndef MIXFS_FILE_BLOCK_H  
#define MIXFS_FILE_BLOCK_H

//一个inode的所有文件块管理，主要是文件逻辑块号到存储设备上块号的映射管理

#include "file_block/file_block_pos.h"
#include "file_buffer/file_buffer.h"
#include "node/inode.h"
#include "mixfs/mixfs.h"

typedef struct mixfs_file_block_map
{
  bool dirty;

  mixfs_ino ino;//注意ino合法问题

  /**
   * 所映射的文件大小
   */
  mixfs_file_block_size size;

  /**
   * 块映射位置用于在查找操作时导航映射结构。当调用 find 函数时，它指向的是文件或目录中的某个位置，这个位置由块编号和偏移量共同组成。
   * 对于查找操作，查找范围小于一个块的大小，也可能会跨越块的边界。因此，块映射必须保存包含偏移量的位置信息，才能保证查找操作正常进行。
   */
  mixfs_file_block_pos bpos;

} mixfs_file_block_map;


/**
 * 打开（初始化）一个块映射, 将 inode 中的块映射数据复制到该映射中.
 * 块映射位置被设置为起始处，因此偏移量为 0 的查找将返回第一个块。

 *
 * @param[in] fs
 * @param[in] ino inode号
 * @param[in] map is a pointer to the map that is opened.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_open (MixFsInfo*  fs,
                               mixfs_ino             ino,
                               mixfs_file_block_map* map);

/**
 *
 * @param[in] fs 
 * @param[in] map is a pointer to the map that is opened.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_close (MixFsInfo* fs,
                                mixfs_file_block_map*   map);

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
int mixfs_file_block_map_find (MixFsInfo*     fs,
                               mixfs_file_block_map*    map,
                               mixfs_file_block_pos*    bpos,
                               mixfs_file_block_no*     block);

/**
 * 按照指定的块数量扩展块映射，即扩展该map对应的inode包含的文件块
 *
 * @param[in] fs
 * @param[in] map
 * @param[in] blocks 是要扩展的块数量
 * @param[out] new_block 包含新增部分的首个块
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_grow (MixFsInfo*   fs,
                               mixfs_file_block_map*  map,
                               size_t                 blocks,
                               mixfs_file_block_no*   new_block);

/**
 * 按照指定的块数量缩减块映射
 *
 * @param[in] fs 
 * @param[in] map 
 * @param[in] blocks 是要缩减的块数量。如果该数量超过映射当前的块数，则映射会被清空
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_shrink (MixFsInfo*    fs,
                                 mixfs_file_block_map*   map,
                                 size_t                  blocks);

/**
 * 释放映射中的所有块
 *
 * @param[in] fs 
 * @param[in] map
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_block_map_free_all (MixFsInfo* fs,
                                   mixfs_file_block_map*   map);

#endif