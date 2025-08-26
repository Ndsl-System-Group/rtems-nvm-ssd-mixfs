#include "mount_me.h"

#include <stdio.h>

#include "const_def.h"
#include "fs_operations.h"
#include "mixfs_info.h"
#include "node/inode.h"

// ****************************** Public API ******************************

int MinifsMountMe(rtems_filesystem_mount_table_entry_t* mt_entry,
                  const void* data) {
  printf("Mounting minifs file system...\n");

  int ret = 0;

  void* nvm_base_ptr = data;

  // TODO(): 传入 node 区域的线性地址
  ret = nvm_accessor_create();
  if (ret != 0) {
    printf("fail to init NvmAccessor\n");
  }

  ret = nvm_allocator_create((void*)nvm_base_ptr,  // TODO(): 指针强转
                             kNvmLength);
  if (ret != 0) {
    printf("fail to init NvmAllocator\n");
  }

  MixFsInfo* mix_fs_info = InitMixFsInfo(nvm_base_ptr, NULL);

  mixfs_ino root_dir_ino;
  ret = mixfs_create_node(
      NULL, &root_dir_ino,
      S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH, "/", 1);
  mix_fs_info->root_dir =
      MIXFS_GET_INODE_HEAD_PTR(root_dir_ino);  // TODO(): 消警告

  mt_entry->fs_info = mix_fs_info;
  mt_entry->ops = &kMixfsOps;

  rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
  // TODO(): 文件 inode 操作表(.c 文件还没暴露出 MixFS_dir_handlers)
  rootloc->handlers = &mixfs_dir_handlers;
  rootloc->node_access = &mix_fs_info->root_dir;

  printf("minifs file system mounted successfully.\n");
  return 0;
}