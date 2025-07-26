#include "minifs.h"

// “hello.txt”文件的读操作
ssize_t minifs_file_read(
    rtems_libio_t* iop,
    void*          buffer,
    size_t         count
) {
    IMFS_linearfile_t *file_node = (IMFS_linearfile_t *)iop->pathinfo.node_access;
    off_t offset = iop->offset;
    ssize_t bytes_to_read = 0;

    printf("==> VFS called our 'minifs_file_read' function! Offset: %lld, Count: %zu\n", (long long)offset, count);

    if (offset < file_node->File.size) {
        bytes_to_read = file_node->File.size - offset;
        printf("    -> File size: %zu, Offset: %lld, Bytes to read: %zd\n", file_node->File.size, (long long)offset, bytes_to_read);
        if (bytes_to_read > count) {
            bytes_to_read = count;
        }
        memcpy(buffer, file_node->direct + offset, bytes_to_read);
        iop->offset += bytes_to_read;
    }
    return bytes_to_read;
}

// 定义文件操作的handlers表
const rtems_filesystem_file_handlers_r minifs_file_handlers = {
    .open_h = rtems_filesystem_default_open, // 使用默认open
    .close_h = rtems_filesystem_default_close, // 使用默认close
    .read_h = minifs_file_read,
    .write_h = rtems_filesystem_default_write, // 返回只读错误
    .ioctl_h = rtems_filesystem_default_ioctl,
    .lseek_h = rtems_filesystem_default_lseek,
    .fstat_h = rtems_filesystem_default_fstat, // 借用IMFS的fstat
    .ftruncate_h = rtems_filesystem_default_ftruncate,
    .fsync_h = rtems_filesystem_default_fsync_or_fdatasync,
    .fdatasync_h = rtems_filesystem_default_fsync_or_fdatasync,
    .fcntl_h = rtems_filesystem_default_fcntl,
    .kqfilter_h = rtems_filesystem_default_kqfilter,
    .mmap_h = rtems_filesystem_default_mmap,
    .poll_h = rtems_filesystem_default_poll,
    .readv_h = rtems_filesystem_default_readv,
    .writev_h = rtems_filesystem_default_writev
};