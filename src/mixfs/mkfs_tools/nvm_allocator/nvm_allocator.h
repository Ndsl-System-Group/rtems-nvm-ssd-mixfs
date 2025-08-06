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

int InitNvmAllocator(void *nvm_address, size_t nvm_length);
void FreeNvmAllocator(void);

void *NvmCurrentAddress(void);
void *NvmAlloc(size_t size);
void NvmClear(void);

// ****************************** Private API ******************************

size_t PtrToOffset(void *ptr);
void *OffsetToPtr(size_t offset);