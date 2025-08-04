#pragma once

#include <stdbool.h>

#include "tools/interval_list.h"

typedef struct SsdFreeBlockManager {
  bool valid;
  IntervalList free_interval_list_head;
  uint32_t ssd_block_num;
  uint32_t ssd_free_block_num;
  uint32_t alloc_ptr;
} SsdFreeBlockManager;

// ****************************** Public API ******************************

SsdFreeBlockManager* InitSsdFreeBlockManager(SsdFreeBlockManager* this,
                                             uint32_t ssd_block_num);

void DestroySsdFreeBlockManager(SsdFreeBlockManager* this);

int AllocSsdBlock(SsdFreeBlockManager* this, uint64_t alloc_block_num);

int FreeSsdBlock(SsdFreeBlockManager* this, uint32_t free_lba,
                 uint64_t free_block_num);