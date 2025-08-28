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

  MixFsInfo* mix_fs_info = InitMixFsInfo(nvm_base_ptr, NULL);

  // TODO(): 传入 node 区域的线性地址
  ret = nvm_accessor_create();
  if (ret != 0) {
    printf("fail to init NvmAccessor\n");
  }

  ret = nvm_allocator_create(
      (void*)nvm_base_ptr + mix_fs_info->super_block->inode_section_offset +
          sizeof(mixfs_dinode_t),  // TODO(): 指针强转
      kNvmLength - mix_fs_info->super_block->inode_section_offset +
          sizeof(mixfs_dinode_t));
  if (ret != 0) {
    printf("fail to init NvmAllocator\n");
  }

  mt_entry->fs_info = mix_fs_info;
  mt_entry->ops = &kMixfsOps;

  rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
  rootloc->mt_entry = mt_entry;
  rootloc->handlers = &mixfs_dir_handlers;

  void* root_node_ptr =
      (void*)nvm_base_ptr + mix_fs_info->super_block->root_inode_offset;
  if (increase_reference(root_node_ptr) != 0) {
    return -EIO;
  }
  rootloc->node_access = root_node_ptr;

  printf("minifs file system mounted successfully.\n");
  return 0;
}