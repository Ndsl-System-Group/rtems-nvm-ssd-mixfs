#pragma once

#include <rtems/imfsimpl.h>
#include <rtems/diskdevs.h>
#include <rtems/chain.h>

#include "mkfs_tools/super_block.h"
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

typedef struct MixFsInfo {
  SuperBlock* super_block;

  dev_t device_id;
  int device;//设备打开描述符
  rtems_disk_device* disk; //SSD设备
  SsdAccessor* ssd_accessor;  // 使用内存模拟 SSD

  SsdFreeBlockManager* ssd_free_block_manager;
  void* inode_manager;
  void* ssa_manager;
  void* nvm_allocator;

  IMFS_directory_t* root_dir;

  rtems_recursive_mutex lock;


  rtems_chain_control buffers;
  uint32_t buffers_count;

} MixFsInfo;

// ****************************** Public API ******************************

extern MixFsInfo* g_mix_fs_info;

MixFsInfo* InitMixFsInfo(void);

void MixfsLockInit(MixFsInfo* this);
void MixfsLock(MixFsInfo* this);
void MixfsUnlock(MixFsInfo* this);
