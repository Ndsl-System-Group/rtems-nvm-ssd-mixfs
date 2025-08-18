#include "mount_me.h"

#include <stdio.h>

#include "const_def.h"
#include "fs_operations.h"
#include "mixfs.h"

// ****************************** Public API ******************************

int MinifsMountMe(rtems_filesystem_mount_table_entry_t* mt_entry,
                  const void* data) {
  printf("Mounting minifs file system...\n");

  int ret = 0;

  MixFsInfo* mix_fs_info = InitMixFsInfo();

  // TODO(): 传入 node 区域的线性地址
  int ret = nvm_allocator_create(mix_fs_info->super_block->inode_section_offset,
                                 kNvmLength);
  if (ret != 0) {
    printf("fail to init NvmAllocator\n");
  }

  mixfs_dinode_t* root_dir = mix_fs_info->root_dir;

  mixfs_ino root_dir_ino;
  ret = mixfs_node_init(
      NULL, &root_dir_ino,
      S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH, "/", 1);

  mt_entry->fs_info = mix_fs_info;
  mt_entry->ops = &kMixfsOps;

  rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
  // TODO(): 文件 inode 操作表(.c 文件还没暴露出 MixFS_dir_handlers)
  // rootloc->handlers = &MixFS_dir_handlers;
  rootloc->node_access = &mix_fs_info->root_dir;

  printf("minifs file system mounted successfully.\n");
  return 0;
}