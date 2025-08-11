#pragma once

#include <stdbool.h>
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

void *NvmCurrentAddress(NvmAllocator *this);
void *NvmAlloc(NvmAllocator *this, size_t size);
void NvmClear(NvmAllocator *this);

// ****************************** Private API ******************************

size_t PtrToOffset(NvmAllocator *this, void *ptr);
void *OffsetToPtr(NvmAllocator *this, size_t offset);