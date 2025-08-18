#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct NvmAllocator {
  bool valid;
  void *base_address;
  size_t total_size;
  size_t current_offset;
} NvmAllocator;

// ****************************** Public API ******************************

NvmAllocator *InitNvmAllocator(void *nvm_address, size_t nvm_length);
void FreeNvmAllocator(NvmAllocator *this);

uint64_t NvmCurrentOffset(NvmAllocator *this);
void *NvmAlloc(NvmAllocator *this, size_t size);
void NvmClear(NvmAllocator *this);

size_t PtrToOffset(NvmAllocator *this, void *ptr);
void *OffsetToPtr(NvmAllocator *this, size_t offset);