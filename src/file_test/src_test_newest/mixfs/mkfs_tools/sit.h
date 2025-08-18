#pragma once

#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nvm_allocator/nvm_allocator.h"
#include "tools/bitmap.h"

typedef struct Sit {
  uint64_t bit_map_offset;
  uint32_t size;
} Sit;

// ****************************** Public API ******************************

Sit *InitSit(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks);

// TODO(): 转发 & 更新 bitmap