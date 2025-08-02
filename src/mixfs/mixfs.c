#include "mixfs.h"

#include <errno.h>
#include <stdio.h>

#include "ssd_accessor/ssd_accessor.h"

MixFsInfo *g_mix_fs_info = NULL;

// ****************************** Public API ******************************

// TODO(): 加锁问题，把初始化做成静态函数，里面持有一个锁？
// TODO(): 错误处理
int InitMixFsInfo(MixFsInfo *this) {
  if (this == NULL) {
    g_mix_fs_info = calloc(1, sizeof(MixFsInfo));
    if (g_mix_fs_info == NULL) {
      printf("Failed to allocate memory for MixFsInfo.\n");
      return -ENOMEM;
    }
  }

  int ret;

  // TODO(): 使用物理地址初始化 accessor，然后访问超级块内容
  // Accessor *accessor = NULL;
  // InitAccessor(accessor, PHYCIAL_ADDRESS, PHYCIAL_ADDRESS_LENGTH);
  // g_mix_fs_info->super_block = read_nvm(0, BLOCK_SIZE);
  // g_mix_fs_info->nvm_accessor = accessor;

  // TODO(): SSD 访问器
  SsdAccessor *ssd_accessor = NULL;
  ret = InitSsdAccessor(ssd_accessor, 0);
  if (ret != 0) {
    printf("fail to init SsaAccessor\n");
    goto fail;
  }
  g_mix_fs_info->ssd_accessor = ssd_accessor;

  // g_mix_fs_info->device_id = 0;

  // TODO(): SSD 块管理器：利用 SIT 即可
  // SsdBlockManager ssd_block_manager = NULL;
  // InitBlockManager(ssd_block_manager,
  // g_mix_fs_info->super_block->sit_offset);
  // g_mix_fs_info->ssd_block_manager = ssd_block_manager;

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

  mxifs_init_lock(g_mix_fs_info);

  // this = g_mix_fs_info;
fail:
}

void MixfsLockInit(MixFsInfo* this){
  if (this == NULL) {
      printf("ERROR: Attempted to lock NULL file system instance.\n");
      // 这里通常会触发断言或致命错误
      return;
  }
  rtems_recursive_mutex_init(&this->lock, "mixfs_info_lock");
}

void MixfsLock(MixFsInfo* this){
  if (this == NULL) {
        printf("ERROR: Attempted to lock NULL file system instance.\n");
        // 这里通常会触发断言或致命错误
        return;
    }
    rtems_recursive_mutex_lock(&this->lock);
}

void MixfsUnlock(MixFsInfo* this) {
    if (this == NULL) {
        printf("ERROR: Attempted to unlock NULL file system instance.\n");
        // 这里通常会触发断言或致命错误
        return;
    }
    rtems_recursive_mutex_unlock(&this->lock);
}
