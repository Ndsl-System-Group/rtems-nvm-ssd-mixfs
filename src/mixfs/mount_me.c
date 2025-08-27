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

  mt_entry->fs_info = mix_fs_info;
  mt_entry->ops = &kMixfsOps;

  rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
  rootloc->mt_entry = mt_entry;
  rootloc->handlers = &mixfs_dir_handlers;
  printf(
      "nvm_base_ptr before pointer calculate is %p, root_inode_offset is %x \n",
      nvm_base_ptr, mix_fs_info->super_block->root_inode_offset);
  rootloc->node_access =
      (char*)nvm_base_ptr + mix_fs_info->super_block->root_inode_offset;
  printf("rootloc->node_access is %p \n", rootloc->node_access);

  printf("minifs file system mounted successfully.\n");
  return 0;
}