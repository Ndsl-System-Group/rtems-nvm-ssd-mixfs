#pragma once

#include <errno.h>
#include <malloc.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "nvm_allocator/nvm_allocator.h"

typedef struct CheckPoint {
  bool valid;
  uint32_t check_point_size;
} CheckPoint;

// ****************************** Public API ******************************

CheckPoint* InitCheckPoint(NvmAllocator* nvm_allcoator);