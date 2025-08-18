#pragma once

#include <rtems/fs.h>

// ****************************** Public API ******************************

int MinifsMountMe(rtems_filesystem_mount_table_entry_t* mt_entry,
                  const void* data);