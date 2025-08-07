#include "ssd_free_block_manager.h"

#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stdio.h>

#include "const_def.h"
#include "tools/interval_list.h"

static SsdFreeBlockManager *g_ssd_block_manager = NULL;
static pthread_mutex_t g_manager_creation_lock = PTHREAD_MUTEX_INITIALIZER;

// ****************************** Private API ******************************

IntervalNode *FindFreeIntervalByLba(SsdFreeBlockManager *this, uint32_t lba) {
  if (this == NULL || this->valid == false || lba > this->ssd_block_num) {
    return NULL;
  }

  IntervalNode *free_interval_list_head =
      GetIntervalListHead(&this->free_interval_list);

  IntervalNode *current_free_interval =
      NextIntervalNode(free_interval_list_head);

  while (current_free_interval != free_interval_list_head) {
    if (CheckIndexInInterval(current_free_interval, lba) ||
        GetIntervalStart(current_free_interval) > lba) {
      break;
    }
    current_free_interval = NextIntervalNode(current_free_interval);
  }

  if (current_free_interval == free_interval_list_head) {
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
  uint32_t end = lba + length - 1;
  printf("start: %lu , end: %lu, length: %lu \n", start, end, length);
  printf("ssd_block_num: %lu, ssd_free_block_num: %lu\n", this->ssd_block_num,
         this->ssd_free_block_num);
  if (start > this->ssd_block_num || end > this->ssd_block_num) {
    return NULL;
  }

  IntervalNode *free_interval_list_head =
      GetIntervalListHead(&this->free_interval_list);
  IntervalNode *current_free_interval =
      NextIntervalNode(free_interval_list_head);

  while (current_free_interval != free_interval_list_head) {
    uint32_t current_start = GetIntervalStart(current_free_interval);
    uint32_t current_end = GetIntervalEnd(current_free_interval);

    if (start <= current_end && end >= current_start) {
      return NULL;
    }

    if (current_start > end) {
      break;
    }

    current_free_interval = NextIntervalNode(current_free_interval);
  }

  return current_free_interval;
}

// ****************************** Public API ******************************

SsdFreeBlockManager *InitSsdFreeBlockManager(uint32_t ssd_block_num) {
  pthread_mutex_lock(&g_manager_creation_lock);

  if (g_ssd_block_manager == NULL || g_ssd_block_manager->valid == false) {
    g_ssd_block_manager = calloc(1, sizeof(SsdFreeBlockManager));
    if (g_ssd_block_manager == NULL) {
      goto fail_calloc;
    }

    g_ssd_block_manager->ssd_block_num = ssd_block_num;
    g_ssd_block_manager->ssd_free_block_num = 0;
    g_ssd_block_manager->alloc_ptr = 0;

    if (InitIntervalList(&g_ssd_block_manager->free_interval_list) != 0) {
      goto fail_init_interval_list;
    };
    if (pthread_mutex_init(&g_ssd_block_manager->lock, NULL) != 0) {
      goto fail_init_mutex;
    };
    g_ssd_block_manager->valid = true;
  }

  pthread_mutex_unlock(&g_manager_creation_lock);
  return g_ssd_block_manager;

fail_init_mutex:
  DestroyIntervalList(&g_ssd_block_manager->free_interval_list);

fail_init_interval_list:
  free(g_ssd_block_manager);
  g_ssd_block_manager = NULL;

fail_calloc:
  pthread_mutex_unlock(&g_manager_creation_lock);
  return NULL;
}

void DestroySsdFreeBlockManager(SsdFreeBlockManager *this) {
  pthread_mutex_lock(&g_manager_creation_lock);

  if (this == NULL || this->valid == false) {
    pthread_mutex_unlock(&g_manager_creation_lock);
    return;
  }

  pthread_mutex_lock(&this->lock);

  DestroyIntervalList(&this->free_interval_list);
  this->valid = false;
  g_ssd_block_manager = NULL;

  pthread_mutex_unlock(&this->lock);
  pthread_mutex_destroy(&this->lock);

  free(this);

  pthread_mutex_unlock(&g_manager_creation_lock);
}

int AllocSsdBlock(SsdFreeBlockManager *this, uint64_t alloc_block_num) {
  if (this == NULL || alloc_block_num == 0) {
    return -EINVAL;
  }

  pthread_mutex_lock(&this->lock);

  int ret = 0;
  if (this->valid == false) {
    ret = -EINVAL;
    goto fail;
  }
  if (alloc_block_num > this->ssd_free_block_num) {
    ret = -ENOSPC;
    goto fail;
  }

  IntervalNode *current_free_interval = FindCurrentFreeInterval(this);
  if (current_free_interval == NULL) {
    ret = -EINVAL;
    goto fail;
  }

  IntervalNode *start_free_interval = current_free_interval;
  int allocated_lba_index = -ENOSPC;

  do {
    if (current_free_interval !=
            GetIntervalListHead(&this->free_interval_list) &&
        GetIntervalLength(current_free_interval) >= alloc_block_num) {
      uint32_t old_start = GetIntervalStart(current_free_interval);
      uint32_t old_end = GetIntervalEnd(current_free_interval);
      uint32_t old_length = GetIntervalLength(current_free_interval);

      if (old_length == alloc_block_num) {
        DelIntervalNode(current_free_interval);
      } else {
        uint32_t new_start = old_start + alloc_block_num;
        SetIntervalStart(current_free_interval, new_start);
        SetIntervalEnd(current_free_interval, old_end);
      }

      allocated_lba_index = old_start;
      this->alloc_ptr =
          (allocated_lba_index + alloc_block_num) % this->ssd_block_num;
      this->ssd_free_block_num -= alloc_block_num;
      break;
    }

    current_free_interval = NextIntervalNode(current_free_interval);
  } while (current_free_interval != start_free_interval);
  pthread_mutex_unlock(&this->lock);

  return allocated_lba_index;

fail:
  pthread_mutex_unlock(&this->lock);
  return ret;
}

int FreeSsdBlock(SsdFreeBlockManager *this, uint32_t free_lba,
                 uint64_t free_block_num) {
  if (this == NULL || free_block_num == 0 || free_lba == 0) {
    return -EINVAL;
  }

  pthread_mutex_lock(&this->lock);

  if (this->valid == false || free_lba >= this->ssd_block_num ||
      free_block_num > this->ssd_block_num - free_lba) {
    pthread_mutex_unlock(&this->lock);
    return -EINVAL;
  }

  IntervalNode *after_gap_interval =
      FindGapByLba(this, free_lba, free_block_num);
  if (after_gap_interval == NULL) {
    pthread_mutex_unlock(&this->lock);
    return -EPERM;
  }

  IntervalNode *new_interval = AllocIntervalNode(free_lba, free_block_num);
  AddBeforeIntervalNode(&this->free_interval_list, after_gap_interval,
                        new_interval);
  this->ssd_free_block_num += free_block_num;

  pthread_mutex_unlock(&this->lock);

  return 0;
}
