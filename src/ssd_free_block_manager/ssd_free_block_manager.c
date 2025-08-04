#include "ssd_free_block_manager.h"

#include <errno.h>
#include <malloc.h>
#include <rtems.h>

#include "const_def.h"
#include "tools/interval_list.h"

static SsdFreeBlockManager *g_ssd_block_manager = NULL;

// ****************************** Private API ******************************

IntervalNode *FindFreeIntervalByLba(SsdFreeBlockManager *this, uint32_t lba) {
  if (this == NULL || this->valid == false) {
    return NULL;
  }

  IntervalNode *current_free_interval =
      NextIntervalNode(&this->free_interval_list_head);

  while (current_free_interval != &this->free_interval_list_head) {
    if (CheckIndexInInterval(current_free_interval, lba)) {
      break;
    }
    current_free_interval = NextIntervalNode(current_free_interval);
  }

  if (current_free_interval == &this->free_interval_list_head) {
    return NULL;
  }
  return current_free_interval;
}

IntervalNode *FindCurrentFreeInterval(SsdFreeBlockManager *this) {
  return FindFreeIntervalByLba(this, this->alloc_ptr);
}

IntervalNode *FindGapByLba(SsdFreeBlockManager *this, uint32_t lba,
                           uint32_t length) {
  if (this == NULL || this->valid == false) {
    return NULL;
  }

  uint32_t start = lba;
  uint32_t end = lba + length;

  IntervalNode *current_free_interval =
      NextIntervalNode(&this->free_interval_list_head);
  IntervalNode *next_free_interval = NextIntervalNode(current_free_interval);

  while (next_free_interval != &this->free_interval_list_head) {
    if (GetIntervalEnd(current_free_interval) < start &&
        end < GetIntervalStart(next_free_interval)) {
      break;
    }
  }

  return current_free_interval;
}

// ****************************** Public API ******************************

SsdFreeBlockManager *InitSsdFreeBlockManager(SsdFreeBlockManager *this,
                                             uint32_t ssd_block_num) {
  if (g_ssd_block_manager == NULL || g_ssd_block_manager->valid == false) {
    g_ssd_block_manager = calloc(1, sizeof(SsdFreeBlockManager));
    if (g_ssd_block_manager == NULL) {
      return NULL;
    }

    g_ssd_block_manager->ssd_block_num = ssd_block_num;
    g_ssd_block_manager->ssd_free_block_num = 0;
    g_ssd_block_manager->alloc_ptr = 0;
    SetIntervalStart(&this->free_interval_list_head,
                     &g_ssd_block_manager->free_interval_list_head, 0);
    SetIntervalLength(&g_ssd_block_manager->free_interval_list_head, 1);
    g_ssd_block_manager->valid = true;
  }
  return g_ssd_block_manager;
}

void DestroySsdFreeBlockManager(SsdFreeBlockManager *this) {
  if (this == NULL || this->valid == false) {
    return;
  }

  this->valid = false;
  free(this);
}

int AllocSsdBlock(SsdFreeBlockManager *this, uint64_t alloc_block_num) {
  if (this == NULL || this->valid == false || alloc_block_num == 0) {
    return -EINVAL;
  }
  if (alloc_block_num > this->ssd_free_block_num) {
    return -ENOMEM;
  }

  uint32_t allocated_lba_index = 0;

  IntervalNode *current_free_interval = FindCurrentFreeInterval(this);
  do {
    if (GetIntervalLength(current_free_interval) >= alloc_block_num) {
      uint32_t old_start = GetIntervalStart(current_free_interval);
      allocated_lba_index = old_start;
      uint32_t new_start = old_start + alloc_block_num;
      SetIntervalStart(&this->free_interval_list_head, current_free_interval,
                       new_start);
      this->alloc_ptr += alloc_block_num;
      break;
    }
    current_free_interval = NextIntervalNode(current_free_interval);
  } while (current_free_interval != &this->free_interval_list_head);
  return allocated_lba_index;
}

int FreeSsdBlock(SsdFreeBlockManager *this, uint32_t free_lba,
                 uint64_t free_block_num) {
  if (this == NULL || this->valid == false || free_block_num == 0 ||
      free_lba == 0) {
    return -EINVAL;
  }
  if (free_lba + free_block_num > this->ssd_free_block_num) {
    return -EINVAL;
  }

  IntervalNode *pre_interval = FindGapByLba(this, free_lba, free_block_num);
  IntervalNode *new_interval = AllocIntervalNode(&this->free_interval_list_head,
                                                 free_lba, free_block_num);
  AddAfterIntervalNode(&this->free_interval_list_head, pre_interval,
                       new_interval);

  return 0;
}
