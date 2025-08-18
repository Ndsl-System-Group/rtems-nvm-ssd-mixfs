#ifndef MIXFS_DATAFILE_H  
#define MIXFS_DATAFILE_H

#include <rtems/libio_.h>

#include"file_block/file_block.h"
#include"file_buffer/file_buffer.h"
#include"node/inode.h"

typedef struct file_shared
{
  //file_shared以链表组织
  rtems_chain_node link;

  int references;

  mixfs_finode_t* inode;

  //文件映射
  mixfs_file_block_map map;

  // //文件大小
  // mixfs_file_block_size size;

  // //最后一次访问文件的时间
  // mixfs_time atime;

  // //最后一次修改文件的时间
  // mixfs_time mtime;

  // //最后一次修改 inode 的时间
  // mixfs_time ctime;

  MixFsInfo* fs;

} file_shared;

/**
 * 管理一个打开文件的文件数据
 */
typedef struct file_handle
{
  /**
   * Special flags that can be controlled by the fctrl call.
   */
  int flags;

  file_buffer_handle buffer;

  //文件句柄操作的块位置
  mixfs_file_block_pos bpos;

  file_shared* shared;

} file_handle;


#define file_data(_f) \
  (file_buffer_data (&(_f)->buffer) + (_f)->bpos.boff)

#define file_fs(_f) ((_f)->shared->fs)

#define file_inode(_f) (&(_f)->shared->inode)

#define file_map(_f) (&(_f)->shared->map)

#define file_bpos(_f) (&(_f)->bpos)

#define file_block(_f) ((_f)->bpos.bno)

#define file_block_offset(_f) ((_f)->bpos.boff)

#define file_set_bpos(_f, _p) \
  mixfs_file_block_get_bpos (file_fs (_f), _p, (&(_f)->bpos))

#define file_buffer(_f) (&(_f)->buffer)

/**
 * Update the access time field of the inode when reading if flagged to do so.
 */
#define file_update_atime(_f) \
  (true)//TODO

/**
 * Update the modified time field of the inode when writing if flagged to do so.
 */
#define file_update_mtime(_f) \
  (true)//TODO

/**
 * Update the length field of the inode.
 */
#define file_update_length(_f) \
  (true)//TODO


// #define file_get_size(_f) \
//    (&(_f)->shared->size)

// #define file_size(_f) \
//   file_shared_get_size (file_fs (_f), (_f)->shared)

// #define file_size_count(_f) \
//   file_shared_get_block_count ((_f)->shared)

// #define file_size_offset(_f) \
//   file_shared_get_block_offset ((_f)->shared)

#define file_get_inode_head(_f) (&((_f)->shared->inode->inode_head))

static inline off_t file_size(file_handle* _f) {
    if (!_f || !_f->shared || !_f->shared->inode) return 0;
    mixfs_file_block_size temp_size;
    temp_size.count = _f->shared->inode->inode_head.block_count;
    temp_size.offset = _f->shared->inode->inode_head.block_offset;
    return mixfs_file_block_get_size(file_fs(_f), &temp_size);
}

#define file_size_count(_f) \
  ((_f)->shared->inode->inode_head.block_count)

#define file_size_offset(_f) \
  ((_f)->shared->inode->inode_head.block_offset)


/**
 * Open a file handle.
 *
 * @param[in] fs 
 * @param[in] ino is the inode number of the file to be opened.
 * @param[out] handle will be filled in with the handle pointer.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_open (MixFsInfo*  fs,
               mixfs_ino     ino,
               int           oflag,
               file_handle** handle);

/**
 * Close an open file handle.
 *
 * @param[in] fs 
 * @param[in] handle is the open file handle.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_close (MixFsInfo* fs,
                file_handle* handle);

/**
 * 启动文件某块的 I/O 操作。此调用仅在读取时从块设备请求块，调用后可通过 file_data 接口使用该缓冲区。
 * 可用数据量为从当前文件位置到块末尾的数据量。文件位置在 I/O 结束前不会调整。
 * I/O 请求不能执行超过块末尾的操作，因此该调用会返回可用数据量。
 *
 * @param[in] handle is the file handle.
 * @param[in/out] available is the amount of data available for I/O. read: out  write: in
 * @param[in] read is the I/O operation is a read so the block is read from the media.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_io_start (file_handle* handle,
                   size_t*      available,
                   bool         read);

/**
 * 结束 I/O 操作。文件句柄中持有的所有缓冲区都会返回给缓存。
 * 如果未禁用 inode 更新，且 I/O 为读取操作，则更新 atime 字段；
 * 如果为写入操作，则更新 mtime 字段。
 *
 * @param[in] handle is the file handle.
 * @param[in] size is the amount of data read or written.
 * @param[in] read is the I/O was a read if true else it was a write.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_io_end (file_handle* handle,
                 size_t       size,
                 bool         read);

/**
 * 释放 I/O 资源，不做任何更改。如果缓冲区中的数据已修改且缓冲区未作为已修改状态释放，则数据将会丢失
 *
 * @param[in] handle is the file handle.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_io_release (file_handle* handle);

/**
 * 将文件定位到指定位置。该位置为绝对位置。
 *
 * @param[in] handle The file handle.
 * @param[in] pos is the position to seek to.
 * @param[out] new_pos will contain the actual position.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_seek (file_handle* handle,
               off_t          pos,
               off_t*         new_pos);

/**
 * 将文件大小设置为新大小。此操作可将文件扩展到新的大小。
 *
 * @param[in] handle is the file handle.
 * @param[in] size is the new size of the file.
 * 
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_set_size (file_handle* handle,
                   off_t        new_size);

/**
 * Return the shared file data for an ino.
 *
 * @param[in] fs 
 * @param[in] ino is the inode number to locate the data for.
 * @return file_shared* The shared data or NULL is not located.
 *
 * @retval shared The shared data.
 * @retval NULL No shared file data is located.
 */
file_shared* file_get_shared (MixFsInfo* fs,
                              mixfs_ino  ino);

#endif