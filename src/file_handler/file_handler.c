#include"file_handler/file_handler.h"


int
mixfs_file_open (rtems_libio_t* iop,
                 const char*    pathname,
                 int            oflag,
                 mode_t         mode)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  mixfs_ino    ino;
  file_handle* file;
  int          flags;
  int          rc;

  flags = 0;

  rtems_recursive_mutex_lock(&fs->lock);

  ino = MIXFS_GET_IOP_INO(iop);

  rc = file_open (fs, ino, flags, &file);
  if (rc > 0)
  {
    rtems_recursive_mutex_unlock (&fs->lock);
    return -1;//TODO
  }

  MIXFS_SET_IOP_FILE_HANDLE (iop, file);

  rtems_recursive_mutex_unlock (&fs->lock);
  return 0;
}


int
mixfs_file_close (rtems_libio_t* iop)
{
  file_handle* file = MIXFS_GET_IOP_FILE_HANDLE (iop);
  MixFsInfo* fs = file_fs (file);
  int        rc;

  rtems_recursive_mutex_lock(&fs->lock);

  rc = file_close (fs, file);
  if (rc > 0)
    rc = -1;//TODO

  rtems_recursive_mutex_unlock (&fs->lock);
  return rc;
}


ssize_t
mixfs_file_read (rtems_libio_t* iop,
                 void*          buffer,
                 size_t         count)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  file_handle* file = MIXFS_GET_IOP_FILE_HANDLE (iop);
  off_t        pos;
  uint8_t*     data = buffer;
  ssize_t      read = 0;
  int          rc;

  rtems_recursive_mutex_lock(&fs->lock);

  pos = iop->offset;

  if (pos < file_size (file))
  {
    while (count)
    {
      size_t size = 0;

      rc = file_io_start (file, &size, true);
      if (rc > 0)
      {
        //read = rtems_rfs_rtems_error ("file-read: read: io-start", rc);//TODO
        printf("file-read: read: io-start fail");
        read = -1;
        break;
      }

      if (size == 0)
        break;

      if (size > count)
        size = count;

      memcpy (data, file_data (file), size);

      data  += size;
      count -= size;
      read  += size;

      rc = file_io_end (file, size, true);
      if (rc > 0)
      {
        //read = rtems_rfs_rtems_error ("file-read: read: io-end", rc);//TODO
        printf("file-read: read: io-end fail");
        read = -1;
        break;
      }
    }
  }

  if (read >= 0)
    iop->offset = pos + read;

  rtems_recursive_mutex_unlock (&fs->lock);

  return read;
}

ssize_t
mixfs_file_write (rtems_libio_t* iop,
                  const void*    buffer,
                  size_t         count)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  file_handle* file = MIXFS_GET_IOP_FILE_HANDLE (iop);
  off_t        pos;
  off_t        filesize;
  const uint8_t*         data = buffer;
  ssize_t                write = 0;
  int                    rc;

  rtems_recursive_mutex_lock(&fs->lock);

  pos = iop->offset;
  filesize = file_size (file);
  if (pos > filesize)
  {
    //如果 I/O 操作的位置已超出文件的物理末尾，需要在写入前将文件大小设置为新的长度。后续rtems_rfs_file_io_end函数会进一步扩展文件
    rc = file_set_size (file, pos);
    if (rc)
    {
      rtems_recursive_mutex_unlock (&fs->lock);
      //return rtems_rfs_rtems_error ("file-write: write extend", rc);//TODO
      printf("file-write: write extend fail");
      return -1;
    }

    file_set_bpos (file, pos);
  }
  else if (pos < filesize && rtems_libio_iop_is_append(iop))
  {
    pos = filesize;
    rc = file_seek (file, pos, &pos);
    if (rc)
    {
      rtems_recursive_mutex_unlock (&fs->lock);
      //return rtems_rfs_rtems_error ("file-write: write append seek", rc);//TODO
      printf("file-write: write append seek fail");
      return -1;
    }
  }

  while (count)
  {
    size_t size = count;

    rc = file_io_start (file, &size, false);
    if (rc)
    {
      /*
       * 当写入操作因空间不足而中断，但此前已成功写入部分数据时，优先返回 “已写入的字节数”，而非直接返回错误。
       * inode已经记录了这部分数据对应的磁盘块分配，数据实际已被持久化，因此从应用层视角看，这部分写入是有效的，不应被错误码覆盖。
       */
      if (!write)
      {  
        //write = rtems_rfs_rtems_error ("file-write: write open", rc);//TODO
        printf("file-write: write open fail");
        write = -1;
      }
      break;
    }

    if (size > count)
      size = count;

    memcpy (file_data (file), data, size);

    data  += size;
    count -= size;
    write  += size;

    rc = file_io_end (file, size, false);
    if (rc)
    {
      //write = rtems_rfs_rtems_error ("file-write: write close", rc);//TODO
      printf("file-write: write close fail");
      write = -1;
      break;
    }
  }

  if (write >= 0)
    iop->offset = pos + write;

  rtems_recursive_mutex_unlock (&fs->lock);

  return write;
}


off_t
mixfs_file_lseek (rtems_libio_t* iop,
                  off_t          offset,
                  int            whence)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  file_handle* file = MIXFS_GET_IOP_FILE_HANDLE (iop);
  off_t        old_offset;
  off_t        new_offset;


  rtems_recursive_mutex_lock(&fs->lock);

  old_offset = iop->offset;
  //TODO: iop->pathinfo.handlers->fstat_h!!!!!!!
  if(whence == 2)
  {
    printf("iop->pathinfo.handlers->fstat_h!!!!!!! needed seek fail");
    return 0;
  }
  new_offset = rtems_filesystem_default_lseek_file (iop, offset, whence);
  if (new_offset != -1)
  {
    off_t pos = iop->offset;
    int   rc = file_seek (file, pos, &pos);

    if (rc)
    {
      //rtems_rfs_rtems_error ("file_lseek: lseek", rc);//TODO
      printf("file_lseek: lseek fail");
      iop->offset = old_offset;
      new_offset = -1;
    }
  }

  rtems_recursive_mutex_unlock (&fs->lock);

  return new_offset;
}


int
mixfs_file_ftruncate (rtems_libio_t* iop,
                      off_t          length)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  file_handle* file = MIXFS_GET_IOP_FILE_HANDLE (iop);
  int          rc;

  rtems_recursive_mutex_lock(&fs->lock);

  rc = file_set_size (file, length);
  if (rc)
  {  
    //rc = rtems_rfs_rtems_error ("file_ftruncate: set size", rc);//TODO
    printf("file_ftruncate: set size fail");
    rc = -1;
  }

  rtems_recursive_mutex_unlock (&fs->lock);

  return rc;
}

/**
 * @brief 将文件系统中所有被修改过的(脏)数据缓冲区同步到存储设备。
 *
 * 此函数遍历文件系统实例中 `buffers` 链表上的所有 file_buffer，
 * 检查其 `dirty` 标志。如果为 true，则将其内容写回到内存模拟的SSD中，
 * 并在写入成功后清除 `dirty` 标志。
 *
 * @param iop I/O 请求指针，用于获取文件系统上下文信息。
 * @return 成功返回 0，如果任何写操作失败则返回 -1。
 */
int
mixfs_file_fdatasync(rtems_libio_t* iop)
{
  MixFsInfo*   fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  int          rc = 0;

  rtems_recursive_mutex_lock(&fs->lock);

  rtems_chain_node* node = rtems_chain_first(&fs->buffers);

  while (!rtems_chain_is_tail(&fs->buffers, node))
  {
    file_buffer* buffer_to_sync = (file_buffer*) node;

    // 核心逻辑：只处理脏缓冲区
    if (buffer_to_sync->dirty)
    {
      buffer_block_no pbn = (buffer_block_no)(intptr_t)buffer_to_sync->user;

      if (pbn > 0) 
      {
        if (WriteSsd(fs->ssd_accessor, buffer_to_sync->buffer, pbn) == 0) 
        {
          // 写入成功后，清除脏标志
          buffer_to_sync->dirty = false;
        } 
        else 
        {
          printf("fdatasync: 写入物理块 %u 失败\n", (unsigned int)pbn);
          if (rc == 0) {
              rc = -1; 
              errno = EIO;
          }
        }
      }
    }
    
    node = rtems_chain_next(node);
  }

  rtems_recursive_mutex_unlock(&fs->lock);

  return rc;
}


int
mixfs_file_fstat (const rtems_filesystem_location_info_t* pathloc,
                       struct stat*                       buf)
{
  MixFsInfo *fs = MIXFS_GET_FSINFO_STRUCTURE(pathloc);
  mixfs_ino ino = MIXFS_GET_PATHLOC_INO(pathloc);
  mixfs_finode_t* finode;
  file_shared* shared;
  uint16_t               mode;
  int                    rc;


  rtems_recursive_mutex_lock(&fs->lock);

  finode = MIXFS_GET_FINODE_PTR(ino);

  // if (RTEMS_RFS_S_ISCHR (mode) || RTEMS_RFS_S_ISBLK (mode))//TODO
  // {
  //   buf->st_rdev =
  //     rtems_filesystem_make_dev_t (rtems_rfs_inode_get_block (&inode, 0),
  //                                  rtems_rfs_inode_get_block (&inode, 1));
  // }

  //buf->st_dev     = (dev_t) (uintptr_t)rtems_rfs_fs_device (fs);
  buf->st_ino     = ino;
  buf->st_mode    = mixfs_to_posix_mode(finode->inode_head.mode);
  buf->st_nlink   = finode->inode_head.links;
  buf->st_uid     = finode->inode_head.std_uid;
  buf->st_gid     = finode->inode_head.std_gid;

  buf->st_atime   = finode->inode_head.atime;
  buf->st_mtime   = finode->inode_head.mtime;
  buf->st_ctime   = finode->inode_head.ctime;
  buf->st_blocks  = finode->inode_head.block_count;

  if (S_ISLNK (buf->st_mode))
  {  
    buf->st_size = finode->inode_head.block_offset;
  }
  else
  {
    mixfs_file_block_size temp_size;
    temp_size.count = finode->inode_head.block_count;
    temp_size.offset = finode->inode_head.block_offset; 
    buf->st_size = mixfs_file_block_get_size(fs, &temp_size);
  }

  buf->st_blksize = 4096;//TODO

  rtems_recursive_mutex_unlock(&fs->lock);

  return 0;
}


// const rtems_filesystem_file_handlers_r mixfs_file_handlers = {
//   .open_h      = mixfs_file_open,
//   .close_h     = mixfs_file_close,
//   .read_h      = mixfs_file_read,
//   .write_h     = mixfs_file_write,
//   .ioctl_h     = rtems_filesystem_default_ioctl,
//   .lseek_h     = mixfs_file_lseek,
//   .fstat_h     = rtems_rfs_rtems_fstat,//TODO 需要合并
//   .ftruncate_h = mixfs_file_ftruncate,
//   .fsync_h     = mixfs_fdatasync,//TODO
//   .fdatasync_h = mixfs_fdatasync,
//   .fcntl_h     = rtems_filesystem_default_fcntl,
//   .kqfilter_h  = rtems_filesystem_default_kqfilter,
//   .mmap_h      = rtems_filesystem_default_mmap,
//   .poll_h      = rtems_filesystem_default_poll,
//   .readv_h     = rtems_filesystem_default_readv,
//   .writev_h    = rtems_filesystem_default_writev
// };