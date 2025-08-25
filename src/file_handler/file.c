#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#include "file_block/file_block_pos.h"
#include "file_handler/file.h"
#include "mixfs/mixfs.h"

int file_open (MixFsInfo*    fs,
               mixfs_ino     ino,
               int           oflag,
               file_handle** handle)
{
  file_handle* f_handle;
  file_shared* shared;
  int          rc;

  *handle = NULL;

  /*
   * 分配一个新句柄并初始化 
   */
  f_handle = malloc (sizeof (file_handle));
  if (!f_handle)
    return ENOMEM;

  memset (f_handle, 0, sizeof (file_handle));

  rc = file_buffer_handle_open (fs, &f_handle->buffer);
  if (rc > 0)
  {
    printf (" file-open: buffer handle open failed: %d: %s\n", rc, strerror (rc));
    free (f_handle);
    return rc;
  }

  /*
   * 扫描文件系统中已打开文件的数据列表，查找与该 ino 匹配的项。
   * 如果找到，就增加引用计数并返回该数据的指针。
   */
  shared = file_get_shared (fs, ino);
  if (shared)
  {
    shared->references++;
  }
  else
  {
    /*
     * 不存在则新创建
     */
    shared = malloc (sizeof (file_shared));
    if (!shared)
    {
      file_buffer_handle_close (fs, &f_handle->buffer);
      free (f_handle);
      return ENOMEM;
    }

    memset (shared, 0, sizeof (file_shared));

    shared->inode = MIXFS_GET_FINODE_PTR(ino);

    rc = mixfs_file_block_map_open (fs, MIXFS_GET_FINO_FROM_PTR(shared->inode), &(shared->map));
    if (rc > 0)
    {
      printf ("file-open: block map open failed: %d: %s\n", rc, strerror (rc));
      free (shared);
      file_buffer_handle_close (fs, &f_handle->buffer);
      free (f_handle);
      return rc;
    }

    shared->references = 1;
    shared->fs = fs;

    rtems_chain_append_unprotected (&fs->file_shares, &shared->link);
  }

  f_handle->flags  = oflag;
  f_handle->shared = shared;

  *handle = f_handle;

  return 0;
}


int file_close (MixFsInfo* fs,
                file_handle* handle)
{
  int rc;


  if (handle->shared->references > 0)
    handle->shared->references--;

  if (handle->shared->references == 0)
  {
    rc = mixfs_file_block_map_close (fs, &handle->shared->map);
    if (rc > 0)
    {
      printf ("file-close: map close error: ino=%" PRId32 ": %d: %s\n",
                MIXFS_GET_FINO_FROM_PTR(handle->shared->inode), rc, strerror (rc));
    }

    rtems_chain_extract_unprotected (&handle->shared->link);
    free (handle->shared);
  }

  rc = file_buffer_handle_close (fs, &handle->buffer);
  if (rc > 0)
  {
    printf ("file-close: result: %d: %s\n", rc, strerror (rc));
  }

  free (handle);

  return rc;
}

//启动文件某块的 I/O 操作
int file_io_start (file_handle* handle,
                   size_t*      available,
                   bool         read)
{
  size_t size;

  if (!file_buffer_handle_has_block (&handle->buffer))
  {
    buffer_block_no block;
    bool            request_read;
    int             rc;

    request_read = read;

    rc = mixfs_file_block_map_find (file_fs (handle),
                                    file_map (handle),
                                    file_bpos (handle),
                                    &block);
    if (rc > 0)
    {
      //是否读到文件末尾EOF?
      if (read && (rc == ENXIO))
      {
        *available = 0;
        return 0;
      }

      if (rc != ENXIO)
        return rc;

      rc = mixfs_file_block_map_grow (file_fs (handle),
                                      file_map (handle),
                                      1, &block);
      if (rc > 0)
        return rc;

      request_read = false;
    }
    else
    {
      /*
       * 如果这是一次写操作，需检查写操作是否起始于某个块的内部，或者写入的数据量是否小于一个块的大小。
       * 若是上述情况，则应读取该块对其操作，而非直接获取一个块来填充数据。
       * else中只有写操作写开始偏移为0且写入大小为一整块时write
       */
      if (!read &&
          (file_block_offset (handle) ||
           (*available < 4096)))//TODO
        request_read = true;
    }

    rc = file_buffer_handle_request (file_fs (handle),
                                     file_buffer (handle),
                                     block, request_read);
    if (rc > 0)
      return rc;
  }

  if (read
      && mixfs_file_block_map_last (file_map (handle))
      && mixfs_file_block_map_size_offset (file_map (handle)))
    size = mixfs_file_block_map_size_offset (file_map (handle)); // 读操作且为最后一块时，有效数据量为偏移量（非完整块）
  else
    size = 4096;//TODO  // 其他情况按完整块大小计算

  *available = size - file_block_offset (handle); // 可操作数据量 为 块内剩余空间

  return 0;
}


int file_io_end (file_handle* handle,
                 size_t       size,
                 bool         read)
{
  bool atime;
  bool mtime;
  bool length;
  int  rc = 0;

  if (file_buffer_handle_has_block (&handle->buffer))
  {
    if (!read)
      file_buffer_mark_dirty (file_buffer (handle));
    // 释放缓冲区（若为脏数据，会同步到磁盘）
    rc = file_buffer_handle_release (file_fs (handle),
                                     file_buffer (handle));
    if (rc > 0)
    {
      printf (
        "file-io: end: error on release: %s size=%zu: %d: %s\n", read ? "read" : "write", size, rc, strerror (rc));
      return rc;
    }
  }

  /*
   * 更新句柄的位置。
   * 如果偏移量大于块大小，则增加块编号并调整偏移量。
   * 如果当前是最后一个块，且位置已超过当前大小，则用新的长度更新大小。
   */
  handle->bpos.boff += size;

  if (handle->bpos.boff >= 4096 )//TODO
  {
    handle->bpos.bno++;
    handle->bpos.boff -= 4096;
  }

  length = false;
  mtime = !read;

  if (!read &&
      mixfs_file_block_map_past_end (file_map (handle),
                                     file_bpos (handle)))
  {
    //一次IO操作结束后更改   mixfs_file_block_map_grow已更改size的count
    mixfs_file_block_map_set_size_offset (file_map (handle),
                                          handle->bpos.boff);
    length = true;
  }

  atime  = file_update_atime (handle);
  mtime  = file_update_mtime (handle) && mtime;
  length = file_update_length (handle) && length;//TODO

  mixfs_inode_head_t* inode_head = file_get_inode_head(handle);

  if (atime || mtime)
  {
    struct timespec ts;
    rtems_clock_get_realtime(&ts);
    // if (read && atime)
    //   handle->shared->atime = (mixfs_time)ts.tv_sec;
    // if (!read && mtime)
    //   handle->shared->mtime = (mixfs_time)ts.tv_sec;
    if (read && atime)
      inode_head->atime = (mixfs_time)ts.tv_sec;
    if (!read && mtime) {
      inode_head->mtime = (mixfs_time)ts.tv_sec;
      inode_head->ctime = (mixfs_time)ts.tv_sec; // 写操作通常也会更新 ctime
    }
  }
  if (length)
  {
    // handle->shared->size.count =
    //   mixfs_file_block_map_count (file_map (handle));
    // handle->shared->size.offset =
    //   mixfs_file_block_map_size_offset (file_map (handle));
    // 更新 inode 中的文件大小信息
    inode_head->block_count = mixfs_file_block_map_count (file_map (handle));
    inode_head->block_offset = mixfs_file_block_map_size_offset (file_map (handle));
  }

  return rc;
}

/**
 * 释放 I/O 资源。如果缓冲区中的数据已修改则写回数据
 */
int file_io_release (file_handle* handle)
{
  int rc = 0;
  if (file_buffer_handle_has_block (&handle->buffer))
    rc = file_buffer_handle_release (file_fs (handle),
                                     file_buffer (handle));
  return rc;
}


int file_seek (file_handle* handle,
               off_t        pos,
               off_t*       new_pos)
{
  /*
   * 该调用仅在位置处于文件的有效部分时才会设置位置。用户可以请求定位到文件末尾之后，然后通过写入操作来扩展文件。
   * posix的lseek 条目说明："尽管 lseek () 可以将文件偏移量定位到文件末尾之后，但该函数本身并不会扩展文件的大小。"
   * 这意味着，只有当执行写入操作时，文件才需要将文件大小设置为该位置。
   */
  if (pos <= file_size (handle))
  {
    file_set_bpos (handle, pos);

    /*
     * 当buffer句柄对应文件中已存在某个块时，需要先确认该块是否对应当前的操作位置。
     * 如果块与当前位置不匹配，则释放buffer句柄的该块。
     * 在后续 I/O 操作开始时（file_io_start），系统会强制去获取新位置对应的块（而非复用旧块）
     */
    if (file_buffer_handle_has_block (&handle->buffer))
    {
      buffer_block_no block;
      int             rc;

      rc = mixfs_file_block_map_find (file_fs (handle),
                                      file_map (handle),
                                      file_bpos (handle),
                                      &block);
      if (rc > 0)
        return rc;
      if (file_buffer_bnum (&handle->buffer) != block)
      {
        rc = file_buffer_handle_release (file_fs (handle),
                                         file_buffer (handle));
        if (rc > 0)
          return rc;
      }
    }
  }
  else
  {
    /*
     * The seek is outside the current file so release any buffer. A write will
     * extend the file.
     */
    int rc = file_io_release (handle);
    if (rc > 0)
      return rc;
  }

  *new_pos = pos;
  return 0;
}


int file_set_size (file_handle* handle,
                   off_t        new_size)
{
  mixfs_file_block_map* map  = file_map (handle);
  off_t                 size;
  int                   rc;

  mixfs_inode_head_t* inode_head = file_get_inode_head(handle);

  size = file_size (handle);
  /*
   * 如果文件大小不变，则不执行任何操作；否则（根据情况）扩大或缩小文件
   * 如果文件大小未发生改变，不更新时间戳
   */
  if (size != new_size)
  {
    if (new_size == 0)
    {
      rc = mixfs_file_block_map_free_all (file_fs (handle), map);
      if (rc > 0)
        return rc;
    }
    else
    {
      if (size < new_size)//扩大,用0填充
      {
        off_t         count;
        uint32_t      length;
        bool          read_block;

        count = new_size - size;
        length = 4096;//TODO
        read_block = false;

        while (count)
        {
          buffer_block_no        block;
          mixfs_file_block_pos   bpos;
          uint8_t*               dst;

          // 步骤 1：获取当前文件末尾的块位置（bpos)
          mixfs_file_block_size current_size = {
              .count = inode_head->block_count,
              .offset = inode_head->block_offset
          };
          mixfs_file_block_size_get_bpos (&current_size, &bpos);
          // 步骤 2：查找该位置对应的磁盘块；若不存在（已到文件尾），则扩容块映射
          rc = mixfs_file_block_map_find (file_fs (handle), map, &bpos, &block);
          if (rc > 0)
          {
            if (rc != ENXIO)
              return rc;
            rc = mixfs_file_block_map_grow (file_fs (handle), map, 1, &block);
            if (rc > 0)
              return rc;
          }
          // 步骤 3：计算当前块需填充的字节数（不超过块大小）
          if (count < (length - bpos.boff))
          {
            length = count + bpos.boff;
            read_block = true; // 需读取原有块数据（避免覆盖）
            mixfs_file_block_map_set_size_offset (map, length);
          }
          else
          {
            mixfs_file_block_map_set_size_offset (map, 0);
          }

          rc = file_buffer_handle_request (file_fs (handle), file_buffer (handle), block, read_block);
          if (rc > 0)
            return rc;
          //填0
          dst = file_buffer_data (&handle->buffer);
          memset (dst + bpos.boff, 0, length - bpos.boff);

          file_buffer_mark_dirty (file_buffer (handle));

          rc = file_buffer_handle_release (file_fs (handle), file_buffer (handle));
          if (rc > 0)
            return rc;

          count -= length - bpos.boff;
        }
      }
      else//缩小
      {
        mixfs_file_block_no blocks;
        uint32_t            offset;

        blocks = mixfs_file_block_map_count (map) - (((new_size - 1) / 4096) + 1);
        offset = new_size % 4096;//TODO

        if (blocks)
        {
          int rc;
          rc = mixfs_file_block_map_shrink (file_fs(handle), file_map(handle), blocks);
          if (rc > 0)
            return rc;
        }

        //mixfs_file_block_map_shrink已更改size的count
        mixfs_file_block_map_set_size_offset (map, offset);

        mixfs_file_block_size new_size = {
            .count = inode_head->block_count,
            .offset = inode_head->block_offset
        };

        if (mixfs_file_block_pos_past_end (file_bpos (handle), &new_size))
          mixfs_file_block_size_get_bpos (&new_size, file_bpos (handle));
      }
    }
  }

  if (file_update_mtime (handle)) {
    struct timespec ts;
    rtems_clock_get_realtime(&ts);
    //handle->shared->mtime = (mixfs_time)ts.tv_sec;
    inode_head->mtime = (mixfs_time)ts.tv_sec;
    inode_head->ctime = (mixfs_time)ts.tv_sec;
  }

  return 0;
}


file_shared* file_get_shared (MixFsInfo* fs,
                              mixfs_ino  ino)
{
  rtems_chain_node* node;
  node = rtems_chain_first (&fs->file_shares);
  while (!rtems_chain_is_tail (&fs->file_shares, node))
  {
    file_shared* shared;
    shared = (file_shared*) node;
    if (MIXFS_GET_FINO_FROM_PTR(shared->inode) == ino)
      return shared;
    node = rtems_chain_next (node);
  }
  return NULL;
}