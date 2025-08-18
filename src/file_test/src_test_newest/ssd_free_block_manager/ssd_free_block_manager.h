#pragma once

#include <pthread.h>
#include <stdbool.h>

#include "tools/interval_list.h"

typedef struct SsdFreeBlockManager {
  uint32_t ssd_block_num;
  uint32_t ssd_free_block_num;
  uint32_t alloc_ptr;
  IntervalList free_interval_list;
  pthread_mutex_t lock;
  bool valid;
} SsdFreeBlockManager;

// ****************************** Public API ******************************

SsdFreeBlockManager* InitSsdFreeBlockManager(uint32_t ssd_block_num);

void DestroySsdFreeBlockManager(SsdFreeBlockManager* this);

int AllocSsdBlock(SsdFreeBlockManager* this, uint64_t alloc_block_num);

int FreeSsdBlock(SsdFreeBlockManager* this, uint32_t free_lba,
                 uint64_t free_block_num);