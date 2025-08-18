#ifndef MIXFS_FILE_BLOCK_POS_H  
#define MIXFS_FILE_BLOCK_POS_H

#include <fcntl.h>

struct MixFsInfo;
typedef struct MixFsInfo MixFsInfo;

//文件块号
typedef uint32_t mixfs_file_block_no;

typedef uint32_t mixfs_file_block_off;

/**
 * 文件位置
 * 绝对位置由块编号乘以块大小再加上偏移量得到。
   block 字段用于存储该位置对应的块编号，作为查找缓存。
 */
typedef struct mixfs_file_block_pos
{
  /**
   * 文件逻辑块号
   */
  mixfs_file_block_no bno;

  /**
   * 块中的偏移
   */
  mixfs_file_block_off boff;

  /**
   * bno 所映射的SSD块编号。0 值无效，表示尚未设置块编号。
   */
  mixfs_file_block_no block;

} mixfs_file_block_pos;

/**
 * 给出 绝对位置 计算 块号和块内偏移
 *
 * @param[in] fs 
 * @param[in] pos is the position as an absolute offset from the start.
 * @param[out] bpos is a pointer to the block position to fill in.
 */
void mixfs_file_block_get_bpos (MixFsInfo*  fs,
                                off_t           pos,
                                mixfs_file_block_pos*  bpos);

/**
 * 给出 块位置 计算 绝对位置.
 *
 * @param[in] fs
 * @param[out] bpos is a pointer to the block position to fill in.
 *
 * @retval offset The absolute offset.
 */
off_t mixfs_file_block_get_pos (MixFsInfo* fs,
                                mixfs_file_block_pos* bpos);


/**
 * Copy a block position.
 *
 * @param[in] _lhs is the left hand side.
 * @param[in] _rhs is the right hand side.
 */
#define mixfs_file_block_copy_bpos(_lhs, _rhs) \
  do { (_lhs)->bno = (_rhs)->bno; \
       (_lhs)->boff = (_rhs)->boff; \
       (_lhs)->block = (_rhs)->block; } while (0)

/**
 *
 * @param[in] bpos
 */
static inline void
mixfs_file_block_set_bpos_zero (mixfs_file_block_pos* bpos)
{
  bpos->bno = 0;
  bpos->boff = 0;
  bpos->block = 0;
}

/**
 * 该文件数据的占据大小
 */
typedef struct mixfs_file_block_size
{
  /**
   * 文件数据占据的块数量。0 表示没有块且长度为零，此时偏移量也应为0
   */
  mixfs_file_block_no count;

  /**
   * 最后一个块的块内的偏移量。偏移量为 0 表示整个块，即下一个未分配块的第一个字节
   */
  mixfs_file_block_off offset;

} mixfs_file_block_size;

/**
 * Copy a block size.
 */
#define mixfs_file_block_copy_size(_lhs, _rhs) \
  do { (_lhs)->count = (_rhs)->count; \
       (_lhs)->offset = (_rhs)->offset; } while (0)

/**
 * 是最后一个块吗？
 */
#define mixfs_file_block_pos_last_block(_p, _s) \
  ((((_p)->bno == 0) && ((_s)->count == 0)) || ((_p)->bno == ((_s)->count - 1)))

/**
 * 判断当前块位置（_p）是否超过文件末尾。
 */
#define mixfs_file_block_pos_past_end(_p, _s) \
  (((_p)->bno && ((_s)->count == 0)) || \
   ((_p)->bno >= (_s)->count) || \
   (((_p)->bno == ((_s)->count - 1)) && ((_p)->boff > (_s)->offset)))

/**
 * 判断当前块位置（_p）的块索引是否超过末尾（仅判断块索引，不考虑块内偏移）
 */
#define mixfs_file_block_pos_block_past_end(_p, _s) \
  (((_p)->bno && ((_s)->count == 0)) || ((_p)->bno >= (_s)->count))

/**
 * 将文件大小信息复制到块位置。
 */
#define mixfs_file_block_size_get_bpos(_s, _b) \
  do { (_b)->bno = (_s)->count; \
       (_b)->boff = (_s)->offset; \
       (_b)->block = 0; \
       if ((_b)->boff) --(_b)->bno; } while (0)

/**
 * 两个文件大小是否相等？
 */
#define mixfs_file_block_size_equal(_lhs, _rhs) \
  (((_lhs)->count == (_rhs)->count) && ((_lhs)->offset == (_rhs)->offset))


/**
 * Zero a block size.
 *
 * @param[in] size 
 */
static inline void
mixfs_file_block_set_size_zero (mixfs_file_block_size* size)
{
  size->count = 0;
  size->offset = 0;
}

/**
 * （文件）大小的绝对位置，计算块数量和偏移量（block_size）
 */
void mixfs_file_block_get_block_size (MixFsInfo*  fs,
                                      off_t           pos,
                                      mixfs_file_block_size*   size);

/**
 * 根据块数量和偏移量计算（文件）大小的绝对位置。
 * 如果块计数为 0，则大小为 0。
 * 如果块数大于 0 且偏移量为 0，则大小为块数乘以块大小；
 * 如果偏移量不为 0，则大小为最后一个块内的偏移量。
 * 例如，若块数为 1 且偏移量为 0，则大小为块大小；若块数为 1 且偏移量为 100，则大小为 100。
 */
off_t mixfs_file_block_get_size (MixFsInfo* fs,
                                 mixfs_file_block_size*  size);

#endif