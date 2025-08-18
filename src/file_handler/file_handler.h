#ifndef MIXFS_DATAFILE_HANDLER_H  
#define MIXFS_DATAFILE_HANDLER_H
#include <inttypes.h>
#include <rtems/inttypes.h>
#include <string.h>

#include"file_handler/file.h"

//TODO 需要挪位置
/**
 * Get the file handle from the I/O pointer.
 *
 * @param _iop The I/O pointer.
 * @return filehandle The file handle
 */
#define MIXFS_GET_IOP_FILE_HANDLE(_iop) \
  ((file_handle*)(_iop)->pathinfo.node_access_2)

/**
 * Set the file handle in the I/O pointer.
 *
 * @param[in] _iop is the I/O pointer.
 * @param[in] _fh is the file handle.
 */
#define MIXFS_SET_IOP_FILE_HANDLE(_iop, _fh) \
  (_iop)->pathinfo.node_access_2 = (_fh)


int
mixfs_file_open (rtems_libio_t* iop,
                 const char*    pathname,
                 int            oflag,
                 mode_t         mode);

int
mixfs_file_close (rtems_libio_t* iop);


ssize_t
mixfs_file_read (rtems_libio_t* iop,
                 void*          buffer,
                 size_t         count);

ssize_t
mixfs_file_write (rtems_libio_t* iop,
                  const void*    buffer,
                  size_t         count);


off_t
mixfs_file_lseek (rtems_libio_t* iop,
                  off_t          offset,
                  int            whence);


int
mixfs_file_ftruncate (rtems_libio_t* iop,
                      off_t          length);

int 
mixfs_file_fdatasync (rtems_libio_t* iop);


int
mixfs_file_fstat (const rtems_filesystem_location_info_t* pathloc,
                  struct stat*                            buf);
#endif