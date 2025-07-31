#include "mount_me.h"

#include <stdio.h>

#include "fs_operations.h"
#include "mixfs.h"

// ****************************** Public API ******************************

int MinifsMountMe(rtems_filesystem_mount_table_entry_t* mt_entry,
                  const void* data) {
  printf("Mounting minifs file system...\n");

  int ret = 0;
  MixFsInfo* mix_fs_info = NULL;
  ret = InitMixFsInfo(mix_fs_info);

  // 1. 初始化根目录节点：初始化根目录的页表项（链表）
  IMFS_directory_t* root_dir = mix_fs_info->root_dir;
  IMFS_node_preinitialize(
      &root_dir->Node,
      &IMFS_mknod_control_dir_default
           .node_control,  // 使用IMFS为目录提供的默认control
      "/",                 // 根目录的名字可以是简单的/
      1,
      S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH |
          S_IXOTH  // 明确告诉它这是一个目录，并设置权限
  );
  IMFS_node_initialize_directory(&mix_fs_info->root_dir->Node, NULL);

  // 4. 挂接操作函数表 (核心步骤)
  mt_entry->fs_info = g_mix_fs_info;
  mt_entry->ops = &kMixfsOps;

  // 5. 设置并初始化文件系统根节点 (mt_fs_root)
  rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
  // TODO(): 文件 inode 操作表
  //   rootloc->handlers = &minifs_file_handlers;
  rootloc->node_access = &mix_fs_info->root_dir->Node;

  rtems_mutex_init(&mix_fs_info->lock, "mixfs_info_lock");

  printf("minifs file system mounted successfully.\n");
  return 0;
}