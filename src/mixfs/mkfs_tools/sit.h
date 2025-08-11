#pragma once

#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/bitmap.h"

typedef struct Sit {
  BitMap *bit_map;
  uint32_t size;
} Sit;

// ****************************** Public API ******************************

Sit *InitSit(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks);

// TODO(): 转发 & 更新 bitmap