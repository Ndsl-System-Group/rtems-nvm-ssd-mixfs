#pragma once

#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SitEntry {
  bool valid;
} SitEntry;

typedef struct Sit {
  SitEntry *sit_array_ptr;  // SIT 下标是 SSD 块号
  uint32_t size;
} Sit;

// ****************************** Public API ******************************

int InitSit(Sit *this, uint32_t total_ssd_blocks);
