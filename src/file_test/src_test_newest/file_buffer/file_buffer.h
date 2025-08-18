#ifndef FILE_BUFFER_H  
#define FILE_BUFFER_H

//buffer缓存SSD块的数据
//同时将file_block与SSD层块对应，包装IO层，与块设备交互的IO函数。使用rtems的libblock库
#include <errno.h>
#include <rtems/bdbuf.h>
#include <rtems/error.h>

#include "mixfs/mixfs.h"
#include"ssd_accessor/ssd_accessor.h"
// typedef rtems_blkdev_bnum  buffer_block_no;
// typedef rtems_bdbuf_buffer file_buffer;
// typedef struct MixFsInfo {

//   SsdAccessor* ssd_accessor;  // 使用内存模拟 SSD
//   rtems_chain_control buffers;
//   uint32_t buffers_count;

// } MixFsInfo;


typedef uint32_t buffer_block_no;

typedef struct file_buffer
{
  rtems_chain_node link;       /**< Link the BD onto a number of lists. */

  uint32_t block;      /**< block number on the device */

  unsigned char*  buffer;//TODO     /**< Pointer to the buffer memory area */

  int   references;              /**< Allow reference counting by owner. */
  void* user;                    /**< User data. */
} file_buffer;

/**
 * 从 RTEMS 的 libblock 缓冲区缓存（BD buffer cache）中请求一个缓冲区
 */
int buffer_io_request (MixFsInfo*      fs,
                       buffer_block_no block,
                       bool            read,
                       file_buffer**   buffer);
/**
 * 释放
 */
int buffer_io_release (file_buffer* buffer,
                       bool         modified);


typedef struct file_buffer_handle
{
  /**
   * buffer被修改过？
   */
  bool dirty;

  buffer_block_no bnum;

  file_buffer* buffer;

} file_buffer_handle;


#define file_buffer_link(_h) (&(_h)->buffer->link)

//给定句柄，返回缓冲区数据区域的起始位置
#define file_buffer_data(_h) ((void*)((_h)->buffer->buffer))

//给定句柄，返回块编号
#define file_buffer_bnum(_h) ((_h)->bnum)


//给定句柄，返回缓冲区的脏状态
#define file_buffer_dirty(_h) ((_h)->dirty)


//给定句柄，返回句柄是否关联了块？
#define file_buffer_handle_has_block(_h) \
  ((_h)->buffer != NULL && (_h)->bnum != 0)//TODO


//给定句柄，将其对应缓冲区标记为脏
#define file_buffer_mark_dirty(_h) ((_h)->dirty = true)


//给定句柄，返回引用计数
#define file_buffer_refs(_h) ((_h)->buffer->references)


//给定句柄，增加引用计数
#define file_buffer_refs_up(_h) ((_h)->buffer->references += 1)


//给定句柄，减少引用计数
#define file_buffer_refs_down(_h) ((_h)->buffer->references -= 1)


/**
 * 请求、填充一个缓冲区
 *
 * @param[in] fs 
 * @param[in] handle 请求的缓冲区所关联的句柄
 * @param[in] block 块编号
 * @param[in] read 
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_handle_request (MixFsInfo*          fs,
                                file_buffer_handle* handle,
                                buffer_block_no     block,
                                bool                read);

/**
 * 释放一个缓冲区。如果缓冲区是脏的，会将缓冲区写入块设备。
 * 函数成功执行完成不表示数据成功写入磁盘，写入块设备操作交给libblock库，可能与此释放操作异步执行
 *
 * @param[in] fs 
 * @param[in] handle 请求的缓冲区所关联的句柄
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_handle_release (MixFsInfo*   fs,
                                file_buffer_handle* handle);

/**
 * 打开（初始化）句柄
 *
 * @param[in] fs 
 * @param[in] handle 
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
static inline int
file_buffer_handle_open (MixFsInfo*   fs,
                         file_buffer_handle* handle)
{
  handle->dirty = false;
  handle->bnum  = 0;
  handle->buffer = NULL;
  return 0;
}

/**
 * @param[in] fs 
 * @param[in] handle
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
static inline int
file_buffer_handle_close (MixFsInfo*   fs,
                          file_buffer_handle* handle)
{
  file_buffer_handle_release (fs, handle);
  handle->dirty = false;
  handle->bnum  = 0;
  handle->buffer = NULL;
  return 0;
}

/**
 * 打开缓冲区（整个文件系统所有缓冲区都）要写入的设备
 *
 * @param[in] name 块设备名称
 * @param[in] fs
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_open (const char* name, MixFsInfo* fs);

/**
 * 
 * @param[in] fs
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_close (MixFsInfo* fs);

/**
 * 将libblock保存缓冲区同步到块设备，真刷！
 *
 * @param[in] fs
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_sync (MixFsInfo* fs);

/**
 * 设置块设备块大小，因为改变了大小，所有缓冲区不适用了，所以此操作需要：
 * 将libblock保存缓冲区同步到块设备，真刷！
 * 该操作暂时不用
 *
 * @param[in] fs 
 * @param[in] size new block size
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int file_buffer_setblksize (MixFsInfo* fs, uint32_t size);

int
file_buffer_handle_write (MixFsInfo* fs, file_buffer_handle* handle);

file_buffer*
scan_chain (rtems_chain_control*   chain,
            uint32_t*              count,
            buffer_block_no        block);

#endif