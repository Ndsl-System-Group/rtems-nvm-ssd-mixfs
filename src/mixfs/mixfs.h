#pragma once

#include <rtems/imfsimpl.h>

#include "mkfs_tools/super_block.h"

typedef struct MixFsInfo {
  SuperBlock super_block;

  dev_t device_id;
  void* ssd_block_manager;
  void* inode_manager;
  void* ssa_manager;
  void* nvm_allocator;
  void* nvm_accessor;
  void* ssd_accessor;

  IMFS_directory_t* root_dir;

  rtems_recursive_mutex lock;
} MixFsInfo;

// ****************************** Public API ******************************

extern MixFsInfo* g_mix_fs_info;

int InitMixFsInfo(MixFsInfo* this);

void mxifs_init_lock(MixFsInfo* fs);
void mixfs_lock(MixFsInfo* fs);
void mixfs_unlock(MixFsInfo* fs);
