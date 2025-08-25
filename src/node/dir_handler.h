#ifndef DIR_HANDLER_H
#define DIR_HANDLER_H

#include <rtems.h>
#include <rtems/fs.h>

#include "node/inode.h"

int rtems_MixFS_dir_open(rtems_libio_t *iop, 
                        const char *path, 
                        int oflag, 
                        mode_t mode);


int rtems_MixFS_dir_close(rtems_libio_t *iop);


ssize_t rtems_MixFS_dir_read(rtems_libio_t *iop, 
                            void *buffer, 
                            size_t count );

int rtems_MixFS_dir_fstat (const rtems_filesystem_location_info_t* pathloc, 
                            struct stat* buf);

#endif