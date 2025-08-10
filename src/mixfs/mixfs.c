#include "mixfs.h"

#include <errno.h>
#include <stdio.h>

#include "const_def.h"

MixFsInfo* g_mix_fs_info = NULL;

// ****************************** Public API ******************************

// TODO(): 错误处理
MixFsInfo* InitMixFsInfo(void) {
  if (g_mix_fs_info == NULL) {
    g_mix_fs_info = calloc(1, kNvmBlockSize);
    if (g_mix_fs_info == NULL) {
      printf("Failed to allocate memory for MixFsInfo.\n");
      return NULL;
    }
  }

  int ret = 0;

  SuperBlock* super_block_ptr =
      (SuperBlock*)kNvmBasePtr;             // NOLINT(performance-no-int-to-ptr)
  void* ssd_base_ptr = (void*)kSsdBasePtr;  // NOLINT(performance-no-int-to-ptr)

  g_mix_fs_info->super_block = super_block_ptr;
  g_mix_fs_info->device_id = 0;

  SsdAccessor* ssd_accessor = InitSsdAccessor(ssd_base_ptr, kSsdSize);
  if (ssd_accessor == NULL) {
    printf("fail to init SsaAccessor\n");
    goto fail;
  }
  g_mix_fs_info->ssd_accessor = ssd_accessor;

  g_mix_fs_info->ssd_free_block_manager =
      InitSsdFreeBlockManager(kSsdSize / kSsdBlockSize);

  // TODO(): Inode 管理器 和 ssa 需要扫描 SIT + SSA
  // InodeManager inode_manager = NULL;
  // InitInodeManager(inode_manager, g_mix_fs_info->super_block->sit_offset,
  // g_mix_fs_info->super_block->ssa_offset);
  // g_mix_fs_info->inode_manager = inode_manager;

  // SsaManager ssa_manager = NULL;
  // InitSsaManager(ssa_manager, g_mix_fs_info->super_block->sit_offset,
  // g_mix_fs_info->super_block->ssa_offset);
  // g_mix_fs_info->ssa_manager = ssa_manager;

  // TODO(): 初始化堆分配器(需要配置信息)
  // Allocator *allocator = NULL;
  // usize_t virture_address = get_virture_address_base(accessor);
  // usize_t virture_address_length = get_virture_address_length(accessor);
  // InitAllocator(allocator, virture_address, virture_address_length,
  // configure);
  // g_mix_fs_info->nvm_allocator = allocator;

  MixfsLockInit(g_mix_fs_info);

  // this = g_mix_fs_info;
fail:
}

void MixfsLockInit(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to lock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_init(&this->lock, "mixfs_info_lock");
}

void MixfsLock(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to lock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_lock(&this->lock);
}

void MixfsUnlock(MixFsInfo* this) {
  if (this == NULL) {
    printf("ERROR: Attempted to unlock NULL file system instance.\n");
    return;
  }
  rtems_recursive_mutex_unlock(&this->lock);
}
