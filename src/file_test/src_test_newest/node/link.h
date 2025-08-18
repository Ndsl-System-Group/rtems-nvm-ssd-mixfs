#ifndef MIXFS_LINK_H
#define MIXFS_LINK_H

#include <rtems.h>

#include "inode.h"

/**
 * Directory unlink modes.
 * unlink() 函数包含了rmdir的逻辑，用这个枚举类型作为区分
 */
typedef enum mixfs_unlink_dir_modes
{
  mixfs_unlink_dir_denied,   /**< Not allowed to unlink a directory. */
  mixfs_unlink_dir_if_empty, /**< Unlink if the directory is empty. */
  mixfs_unlink_dir_allowed   /**< Unlinking of directories is allowed. */
} mixfs_unlink_dir_modes;

int mixfs_link(
  mixfs_ino parent_ino, 
  mixfs_ino target_ino, 
  const char* new_name, 
  size_t new_name_len, 
  bool link_dir
);


int mixfs_ulink(
  mixfs_ino parent_ino, 
  mixfs_ino target_ino, 
  uint32_t entry_off,
  mixfs_unlink_dir_modes dir_mode
);


#endif