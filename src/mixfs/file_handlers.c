#include <rtems/fs.h>
#include <rtems/libio.h>

// 定义文件操作的handlers表
const rtems_filesystem_file_handlers_r kMixFileHandler = {
    .open_h = rtems_filesystem_default_open,    // 使用默认open
    .close_h = rtems_filesystem_default_close,  // 使用默认close
    .read_h = rtems_filesystem_default_read,
    .write_h = rtems_filesystem_default_write,  // 返回只读错误
    .ioctl_h = rtems_filesystem_default_ioctl,
    .lseek_h = rtems_filesystem_default_lseek,
    .fstat_h = rtems_filesystem_default_fstat,  // 借用IMFS的fstat
    .ftruncate_h = rtems_filesystem_default_ftruncate,
    .fsync_h = rtems_filesystem_default_fsync_or_fdatasync,
    .fdatasync_h = rtems_filesystem_default_fsync_or_fdatasync,
    .fcntl_h = rtems_filesystem_default_fcntl,
    .kqfilter_h = rtems_filesystem_default_kqfilter,
    .mmap_h = rtems_filesystem_default_mmap,
    .poll_h = rtems_filesystem_default_poll,
    .readv_h = rtems_filesystem_default_readv,
    .writev_h = rtems_filesystem_default_writev};