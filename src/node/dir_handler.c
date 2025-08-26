#include <dirent.h>
#include <errno.h>
#include <rtems.h>
#include <rtems/bdbuf.h>
#include <rtems/fs.h>
#include <rtems/libio.h>
#include <string.h>
#include <sys/param.h>
#include <sys/stat.h>

#include "mixfs/mixfs_info.h"  // 8.26 联调
#include "node/hashtable.h"
#include "node/inode.h"

/**
 * 打开目录节点，初始化目录文件描述符的相关信息。
 *
 * @param iop   指向目录文件描述符的指针，包含当前目录的 inode 信息等。
 * @param path  目录路径字符串（可选，部分文件系统实现可能会用到）。
 * @param oflag 打开标志，指定打开方式（只读、只写等）。
 * @param mode  创建新目录时的权限（本实现一般忽略）。
 * @return      成功返回 0，失败返回 -1 并设置 errno。
 */
int rtems_MixFS_dir_open(rtems_libio_t *iop, const char *path, int oflag,
                         mode_t mode) {
  MixFsInfo *fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  mixfs_ino ino = MIXFS_GET_IOP_INO(iop);

  mixfs_dinode_t *dinode;

  MixfsLock(fs);

  dinode = MIXFS_GET_DINODE_PTR(ino);
  if (dinode == NULL) {
    // 如果ino有效，理想状态下不会发生这种情况
    MixfsUnlock(fs);
    errno = EIO;
    return -1;
  }

  if (!S_ISDIR(dinode->inode_head.mode)) {
    // 如果不是目录，解锁并设置错误号
    MixfsUnlock(fs);
    errno = ENOTDIR;
    return -1;
  }

  dinode->inode_head.reference_count++;
  iop->offset = 0;

  MixfsUnlock(fs);
  return 0;
}

/**
 * 关闭目录文件
 *
 * @param iop    指向目录文件描述符的指针
 */
int rtems_MixFS_dir_close(rtems_libio_t *iop) {
  MixFsInfo *fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  mixfs_ino ino = MIXFS_GET_IOP_INO(iop);

  mixfs_dinode_t *dinode;

  MixfsLock(fs);

  dinode = MIXFS_GET_DINODE_PTR(ino);
  if (dinode == NULL) {
    // 如果ino有效，理想状态下不会发生这种情况
    MixfsUnlock(fs);
    errno = EIO;
    return -1;
  }

  if (dinode->inode_head.reference_count) {
    dinode->inode_head.reference_count--;
  }

  MixfsUnlock(fs);
  return 0;
}

/**
 * 读取目录内容，将目录项以 struct dirent 结构体的形式填充到 buffer 中。
 *
 * @param iop    指向目录文件描述符的指针，包含当前目录的 inode 信息及偏移量。
 * @param buffer 用户提供的缓冲区，用于存放读取到的 struct dirent 目录项。
 * @param count  缓冲区的字节数，必须大于等于 sizeof(struct dirent)。
 * @return       成功时返回实际读取的字节数，失败时返回 -1 并设置 errno。
 */
ssize_t rtems_MixFS_dir_read(rtems_libio_t *iop, void *buffer, size_t count) {
  MixFsInfo *fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
  mixfs_ino ino = MIXFS_GET_IOP_INO(iop);
  mixfs_dinode_t *dinode;
  size_t byte_read = 0;

  if (count < sizeof(struct dirent)) {
    errno = EINVAL;  // Buffer size is too small
    return -1;
  }

  int current_hash_index = iop->offset;  // MIXFS控制offset为hash table的下标

  MixfsLock(fs);

  dinode = MIXFS_GET_DINODE_PTR(ino);
  if (dinode == NULL) {
    MixfsUnlock(fs);
    errno = EIO;  // Inode not found
    return -1;
  }

  byte_read = mixfs_dir_read(dinode, iop, buffer, count);

  MixfsUnlock(fs);
  return byte_read;
}

/**
 * 获取目录的状态信息，并填充到 stat 结构体中。
 *
 * @param pathloc  指向目录位置描述信息的指针，包含文件系统和 inode 信息。
 * @param buf      用户提供的 stat 结构体指针，用于存放目录的状态信息。
 * @return         成功返回 0，失败返回 -1 并设置 errno。
 */
int rtems_MixFS_dir_fstat(const rtems_filesystem_location_info_t *pathloc,
                          struct stat *buf) {
  // TODO:只有在特定的地址范围才有效，需要错误处理

  MixFsInfo *fs = MIXFS_GET_FSINFO_STRUCTURE(pathloc);
  mixfs_ino ino = MIXFS_GET_PATHLOC_INO(pathloc);
  mixfs_dinode_t *dinode;

  if (buf == NULL) {
    errno = EFAULT;  // Bad address
    return -1;
  }

  MixfsLock(fs);

  dinode = MIXFS_GET_DINODE_PTR(ino);
  if (dinode == NULL) {
    MixfsUnlock(fs);
    errno = EIO;  // Internal error
    return -1;
  }

  dev_t dev = (dev_t)(uintptr_t)fs;
  mixfs_dir_fstat(dev, dinode, buf, ino);

  MixfsUnlock(fs);
  return 0;
}

// int
// MixFS_dir_fdatasync (rtems_libio_t* iop){
//   mixfs_file_system_t *fs = MIXFS_GET_FSINFO_STRUCTURE(&iop->pathinfo);
//   mixfs_ino ino = MIXFS_GET_IOP_INO(iop);

//   rtems_status_code sc;
//   rtems_disk_device* ssd_dev = fs->ssd_device;
//   if(ssd_dev == NULL){
//     errno = EIO;
//     return -1;
//   }

//   sc = rtems_bdbuf_syncdev(ssd_dev);
//   if(sc != RTEMS_SUCCESSFUL){
//     errno = EIO;
//     return -1;
//   }

//   return 0;
// }

const rtems_filesystem_file_handlers_r mixfs_dir_handlers = {  // 8.26 联调
    .open_h = rtems_MixFS_dir_open,
    .close_h = rtems_MixFS_dir_close,
    .read_h = rtems_MixFS_dir_read,
    .write_h = rtems_filesystem_default_write,  // 不允许写目录
    .ioctl_h = rtems_filesystem_default_ioctl,
    .lseek_h = rtems_filesystem_default_lseek_directory,
    .fstat_h = rtems_MixFS_dir_fstat,
    .ftruncate_h = rtems_filesystem_default_ftruncate,
    .fsync_h = rtems_filesystem_default_fsync_or_fdatasync_success,
    .fdatasync_h = rtems_filesystem_default_fsync_or_fdatasync_success,
    .fcntl_h = rtems_filesystem_default_fcntl,
    .kqfilter_h = rtems_filesystem_default_kqfilter,
    .mmap_h = rtems_filesystem_default_mmap,
    .poll_h = rtems_filesystem_default_poll,
    .readv_h = rtems_filesystem_default_readv,
    .writev_h = rtems_filesystem_default_writev};