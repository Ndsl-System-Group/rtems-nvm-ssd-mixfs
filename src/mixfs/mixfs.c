#include "mixfs.h"

#include <errno.h>
#include <stdio.h>

#include "const_def.h"

// ****************************** Public API ******************************

// TODO(): 错误处理
MixFsInfo* InitMixFsInfo(void) {
  MixFsInfo* mix_fs_info = calloc(1, kNvmBlockSize);
  if (mix_fs_info == NULL) {
    printf("Failed to allocate memory for MixFsInfo.\n");
    return NULL;
  }

  SuperBlock* super_block_ptr =
      (SuperBlock*)kNvmBasePtr;             // NOLINT(performance-no-int-to-ptr)
  void* ssd_base_ptr = (void*)kSsdBasePtr;  // NOLINT(performance-no-int-to-ptr)

  mix_fs_info->super_block = super_block_ptr;
  mix_fs_info->device_id = 0;
  mix_fs_info->device = -1;

  SsdAccessor* ssd_accessor = InitSsdAccessor(ssd_base_ptr, kSsdLength);
  if (ssd_accessor == NULL) {
    printf("fail to init SsaAccessor\n");
    goto fail;
  }
  mix_fs_info->ssd_accessor = ssd_accessor;

  SsdFreeBlockManager* ssd_free_block_manager =
      InitSsdFreeBlockManager(kSsdLength / kSsdBlockSize);
  if (ssd_accessor == NULL) {
    printf("fail to init SsdFreeBlockManager\n");
    goto fail;
  }
  mix_fs_info->ssd_free_block_manager = ssd_free_block_manager;

  NodeManager* inode_manager = AllocNodeManager();
  mix_fs_info->inode_manager = inode_manager;

  // TODO(): ssa 需要扫描 SIT + SSA
  Ssa* ssa = InitSsa(NULL, mix_fs_info->super_block->ssd_total_blocks);
  mix_fs_info->ssa = ssa;

  // TODO(): 初始化堆分配器(需要配置信息)
  // Allocator *allocator = NULL;
  // usize_t virture_address = get_virture_address_base(accessor);
  // usize_t virture_address_length = get_virture_address_length(accessor);
  // InitAllocator(allocator, virture_address, virture_address_length,
  // configure);
  // g_mix_fs_info->nvm_allocator = allocator;

  MixfsLockInit(mix_fs_info);

  if (mix_fs_info->super_block->safety_info) {
    // TODO(): 从 SIT 构建 ssd_free_block_manager(扫描位图)
    // Sit* sit = OffsetToPTr(nvm_accessor,
    // mix_fs_info->super_block->sit_offset);
    // TODO(): 从 SSA 构建 ssa
  } else {
    // TODO(): 从 InodeSection 构建 ssd_free_block_manager(从根目录遍历)
    // InodeSection* inode_section = OffsetToPTr(nvm_accessor,
    // mix_fs_info->super_block->inode_section_offset);
    // TODO(): 从 InodeSection 构建 ssa
  }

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
