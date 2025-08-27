#pragma once

#include <rtems/chain.h>
#include <rtems/diskdevs.h>
#include <rtems/imfsimpl.h>

#include "lbn_pbn_mapper/lbn_pbn_mapper.h"
#include "mkfs_tools/ssa.h"
#include "mkfs_tools/super_block.h"
#include "node/inode.h"
#include "node_manager/node_manager.h"
#include "nvm_accessor/nvm_accessor.h"
#include "nvm_malloc/include/NvmAllocator.h"
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

typedef struct MixFsInfo {
  SuperBlock* super_block;

  dev_t device_id;
  int device;                 // 设备打开描述符
  rtems_disk_device* disk;    // SSD设备
  SsdAccessor* ssd_accessor;  // 使用内存模拟 SSD

  // NvmAccessor* nvm_accessor;
  // NvmAllocator* nvm_allocator;

  SsdFreeBlockManager* ssd_free_block_manager;
  NodeManager* inode_manager;
  Ssa* ssa;

  // mixfs_inode_head_t* root_dir;

  rtems_recursive_mutex lock;

  /********************************************/

  rtems_chain_control buffers;
  uint32_t buffers_count;

  rtems_chain_control file_shares;

  LbnPbnMap* lbn_pbn_map;
} MixFsInfo;

// ****************************** Public API ******************************

MixFsInfo* InitMixFsInfo(void* nvm_base_ptr, void* ssd_base_ptr);

void MixfsLockInit(MixFsInfo* this);
void MixfsLock(MixFsInfo* this);
void MixfsUnlock(MixFsInfo* this);
