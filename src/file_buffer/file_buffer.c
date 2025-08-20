#include <sys/stat.h>
#include <inttypes.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>

#include "file_buffer.h"
#include "ssd_accessor/ssd_accessor.h"
#include "lbn_pbn_mapper/lbn_pbn_mapper.h"

//针对块设备
// int
// buffer_io_request (MixFsInfo*         fs,
//                    buffer_block_no    block,
//                    bool               read,
//                    file_buffer**      buffer)
// {
//   rtems_status_code sc;
//   int               rc = 0;

//   if (read)
//     sc = rtems_bdbuf_read (fs->disk, block, buffer);
//   else
//     sc = rtems_bdbuf_get (fs->disk, block, buffer);

//   if (sc != RTEMS_SUCCESSFUL)
//   {
//     rc = EIO;
//   }

//   return rc;
// }

// int
// buffer_io_release (file_buffer* buffer,
//                    bool         modified)
// {
//   rtems_status_code sc;
//   int               rc = 0;

//   if (modified)
//     sc = rtems_bdbuf_release_modified (buffer);
//   else
//     sc = rtems_bdbuf_release (buffer);

//   if (sc != RTEMS_SUCCESSFUL)
//   {
//     rc = EIO;
//   }

//   return rc;
// }

// /**
//  * 扫描链表以查找与块编号匹配的缓冲区并拿出该节点
//  *
//  * @param chain 
//  * @param count 链表上的节点数量
//  * @param block 要查找的块号
//  * @return  rtems_bdbuf_buffer* 找到的缓冲区，若未找到则为 NULL
//  */
// static file_buffer*
// scan_chain (rtems_chain_control*   chain,
//             uint32_t*              count,
//             buffer_block_no        block)
// {
//   file_buffer* buffer;
//   rtems_chain_node* node;

//   node = rtems_chain_last (chain);

//   while (!rtems_chain_is_head (chain, node))
//   {
//     buffer = (file_buffer*) node;

//     if (((buffer_block_no) ((intptr_t)(buffer->user))) == block)
//     {
//       (*count)--;
//       rtems_chain_extract_unprotected (node);
//       rtems_chain_set_off_chain (node);
//       return buffer;
//     }
//     node = rtems_chain_previous (node);
//   }

//   return NULL;
// }

// int
// file_buffer_handle_request (MixFsInfo*   fs,
//                             file_buffer_handle* handle,
//                             buffer_block_no   block,
//                             bool              read)
// {
//   int rc;

//   /*
//    * 若句柄已关联一个缓冲区，先检查是否就是目标块（block），若是则无需重复请求，直接返回，复用句柄减少操作。
//    * 若不是目标块，则释放现有缓冲区（调用buffer_handle_release），避免句柄关联旧数据。
//    */
//   if (file_buffer_handle_has_block(handle))
//   {
//     /*
//      * Treat block 0 as special to handle the loading of the super block TODO block为块设备号不是逻辑号
//      */
//     if (block > 0 && (file_buffer_bnum(handle) == block))
//       return 0;

//     rc = file_buffer_handle_release(fs, handle);
//     if (rc > 0)
//       return rc;
//     handle->dirty = false;
//     handle->bnum = 0;
//   }

//   /*
//    * 首先检查该块号中的数据是否已被请求并已关联到某个句柄。
//    * 如果是，则共享访问权限。在块的不同部分具有独立功能的情况下，缓冲区可以被共享。TODO
//    * 例如，一个索引节点块（inode block）中，文件系统可能需要同时处理该块中的两个索引节点？本系统无索引节点
//    */
//   if (fs->buffers_count > 0)
//   {
//     handle->buffer = scan_chain (&fs->buffers,
//                                  &fs->buffers_count,
//                                  block);
//   }

//   /*
//    * 如果未找到buffer（缓冲区），就向 IO 层请求该缓冲区
//    */
//   if (!file_buffer_handle_has_block (handle))
//   {
//     rc = buffer_io_request (fs, block, read, &handle->buffer);

//     if (rc > 0)
//     {
//       return rc;
//     }

//     rtems_chain_set_off_chain (file_buffer_link(handle));
//   }

//   /*
//    * 增加 该buffer缓存的引用计数 和 文件系统的存在缓冲区总数目
//    */
//   file_buffer_refs_up (handle);
//   rtems_chain_append_unprotected (&fs->buffers,
//                                   file_buffer_link (handle));
//   fs->buffers_count++;

//   handle->buffer->user = (void*) ((intptr_t) block);
//   handle->bnum = block;

//   return 0;
// }

// int
// file_buffer_handle_release (MixFsInfo*   fs,
//                             file_buffer_handle* handle)
// {
//   int rc = 0;

//   if (file_buffer_handle_has_block (handle))
//   {
//     if (file_buffer_refs (handle) > 0)
//       file_buffer_refs_down (handle);

//     if (file_buffer_refs (handle) == 0)
//     {
//       rtems_chain_extract_unprotected (file_buffer_link (handle));
//       fs->buffers_count--;

     
//        handle->buffer->user = (void*) 0;//块号赋为0，代表未使用
//        rc = buffer_io_release (handle->buffer,
//                                file_buffer_dirty (handle));
//     }
//     handle->buffer = NULL;
//   }

//   return rc;
// }

// int
// file_buffer_open (const char* name, MixFsInfo* fs)
// {
//   struct stat st;
//   int rv;

//   fs->device = open (name, O_RDWR);
//   if (fs->device < 0)
//   {
//     printf ("buffer-open: cannot open file\n");
//     return ENXIO;
//   }

//   if (fstat (fs->device, &st) < 0)
//   {
//       printf ("buffer-open: stat '%s' failed: %s\n",
//               name, strerror (errno));
//     return ENXIO;
//   }

//   /*
//    * 判断设备是否为块设备?
//    */
//   if (!S_ISBLK (st.st_mode))
//   {
//     printf ("buffer-open: '%s' is not a block device\n", name);
//     return ENXIO;
//   }

//   /*
//    * Check that device is registred as a block device and lock it.
//    */
//   rv = rtems_disk_fd_get_disk_device (fs->device, &fs->disk);
//   if (rv != 0)
//   {
//     printf ("buffer-open: cannot obtain the disk\n");
//     return ENXIO;
//   }

//   return 0;
// }

// int
// file_buffer_close (MixFsInfo* fs)
// {
//   int rc = 0;

//   /*
//    * 将块大小修改为介质设备的块大小。此操作会释放并同步所有缓冲区。
//    */
//   rc = file_buffer_setblksize (fs, fs->disk->media_block_size);

//   if (rc > 0){
//     printf ("buffer-close: set media block size failed: %d: %s\n", rc, strerror (rc));
//   }

//   if (close (fs->device) < 0)
//   {
//     rc = errno;
//     printf ("buffer-close: file close failed: %d: %s\n", rc, strerror (rc));
//   }

//   return rc;
// }

// int
// file_buffer_sync (MixFsInfo* fs)
// {
//   int result = 0;
//   rtems_status_code sc;

//   sc = rtems_bdbuf_syncdev (fs->disk);
//   if (sc != RTEMS_SUCCESSFUL)
//   {
//     printf ("buffer-sync: device sync failed: %s\n", rtems_status_text (sc));
//     result = EIO;
//   }
//   return result;
// }

// int
// file_buffer_setblksize (MixFsInfo* fs, uint32_t size)
// {
//   int rc;

//   rc = file_buffer_sync (fs);
//   if (rc > 0)
//     printf ("buffer-setblksize: device sync failed: %d: %s\n", rc, strerror (rc));

//   rc = fs->disk->ioctl (fs->disk, RTEMS_BLKIO_SETBLKSIZE, &size);
//   if (rc < 0)
//     rc = errno;

//   return rc;
// }

int
buffer_io_request (MixFsInfo*         fs,
                   buffer_block_no    block,
                   bool               read,
                   file_buffer**      buffer)
{
  return 0;
}

int
buffer_io_release (file_buffer* buffer,
                   bool         modified)
{
  return 0;
}

/**
 * 扫描链表以查找与块编号匹配的缓冲区并拿出该节点
 *
 * @param chain 
 * @param count 链表上的节点数量
 * @param block 要查找的块号
 * @return  rtems_bdbuf_buffer* 找到的缓冲区，若未找到则为 NULL
 */
static file_buffer*
scan_chain (rtems_chain_control*   chain,
            uint32_t*              count,
            buffer_block_no        block)
{
  file_buffer* buffer;
  rtems_chain_node* node;

  node = rtems_chain_last (chain);

  while (!rtems_chain_is_head (chain, node))
  {
    buffer = (file_buffer*) node;

    if (((buffer_block_no) ((intptr_t)(buffer->user))) == block)
    {
      (*count)--;
      rtems_chain_extract_unprotected (node);
      rtems_chain_set_off_chain (node);
      return buffer;
    }
    node = rtems_chain_previous (node);
  }

  return NULL;
}

/**
 * 请求并填充一个缓冲区。
 * 新逻辑：直接从SSD读取（如果需要），不再依赖bdbuf。
 */
int
file_buffer_handle_request (MixFsInfo*   fs,
                            file_buffer_handle* handle,
                            buffer_block_no   block,
                            bool              read)
{
  int rc = 0;

  /* 1. 复用或释放旧句柄 */
  if (file_buffer_handle_has_block(handle))
  {
    if (file_buffer_bnum(handle) == block)
      return 0;

    rc = file_buffer_handle_release(fs, handle);
    if (rc != 0)
      return rc;
  }

  handle->buffer = NULL;
  handle->bnum = 0;
  //handle->dirty = false;

  /* 2. 在文件系统的活跃缓冲区中查找共享缓冲区 */
  if (fs->buffers_count > 0)
  {
    handle->buffer = scan_chain (&fs->buffers, &fs->buffers_count, block);
  }

  /* 3. 如果未找到共享缓冲区，则分配新内存并直接从SSD读取 */
  if (handle->buffer == NULL)
  {
    file_buffer* new_buffer = (file_buffer*) malloc(sizeof(file_buffer));
    if (new_buffer == NULL) return ENOMEM;
    memset(new_buffer, 0, sizeof(file_buffer));

    new_buffer->dirty = false;

    new_buffer->buffer = (unsigned char*) malloc(4096);//TODO

    if (new_buffer->buffer == NULL) {
      free(new_buffer);
      return ENOMEM;
    }

    if (read) {
      //TODO
        //if (LbnPbnMap_Read(fs, block, new_buffer->buffer) < 0) {
        if (ReadSsd(fs->ssd_accessor, new_buffer->buffer, block) < 0) {
            free(new_buffer->buffer);
            free(new_buffer);
            return EIO;
        }
    }
    // 如果 read=false，我们分配了内存但不读，这等价于之前 get 的行为。
    
    handle->buffer = new_buffer;
    rtems_chain_set_off_chain(file_buffer_link(handle));
  }

  /* 4. 引用计数和加入活跃列表 */
  file_buffer_refs_up (handle);
  rtems_chain_append_unprotected (&fs->buffers, file_buffer_link (handle));
  fs->buffers_count++;

  handle->buffer->user = (void*) ((intptr_t) block);
  handle->bnum = block;

  return 0;
}

static int
file_buffer_handle_write (MixFsInfo* fs, file_buffer_handle* handle)
{
    // if (!file_buffer_handle_has_block(handle) || !handle->buffer->dirty) {
    //     // 如果没有关联块，或者没有被标记为脏，则无需写入。
    //     return 0;
    // }
    if (!file_buffer_handle_has_block(handle)) {
        return 0;
    }

    if(!handle->buffer->dirty) {
        return 0;
    }

    // // 调用新的 LBA 写入函数//TODO
    // if (LbnPbnMap_Write(fs, handle->bnum, buffer->buffer) < 0) {
    //     return EIO;
    // }

    if (WriteSsd(fs->ssd_accessor, handle->buffer->buffer, handle->bnum) < 0) {
        return EIO;
    }
    
    // 写入成功后，可以清除脏标记
    handle->buffer->dirty = false;

    return 0;
}


/**
 * 释放一个缓冲区句柄。
 * 处理引用计数和内存释放,写回。
 */
int
file_buffer_handle_release (MixFsInfo*   fs,
                            file_buffer_handle* handle)
{
  if (file_buffer_handle_has_block (handle))
  {
    if (handle->buffer->dirty) {
      // 写回
      file_buffer_handle_write(fs, handle);
    }
    
    if (file_buffer_refs (handle) > 0)
      file_buffer_refs_down (handle);

    // 当引用计数为0时，释放内存
    if (file_buffer_refs (handle) == 0)
    {
      fs->buffers_count--;
      rtems_chain_extract_unprotected (file_buffer_link (handle));
     
      free(handle->buffer->buffer);
      free(handle->buffer);
    }
    
    handle->buffer = NULL;
    handle->bnum = 0;
    //handle->dirty = false;
  }

  return 0;
}

int
file_buffer_open (const char* name, MixFsInfo* fs)
{
  return 0;
}

int
file_buffer_close (MixFsInfo* fs)
{
  return 0;
}

int
file_buffer_sync (MixFsInfo* fs)
{
  return 0;
}

int
file_buffer_setblksize (MixFsInfo* fs, uint32_t size)
{
  return 0;
}

