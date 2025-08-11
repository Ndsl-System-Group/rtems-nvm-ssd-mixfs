#include "nvm_allocator.h"

#include <errno.h>
#include <malloc.h>
#include <memory.h>

// ****************************** Public API ******************************

NvmAllocator *InitNvmAllocator(void *nvm_address, size_t nvm_length) {
  if (nvm_length == 0) {
    fprintf(stderr, "Invalid NVM address or length.\n");
    return NULL;
  }

  NvmAllocator *nvm_allocator = calloc(1, sizeof(NvmAllocator));
  if (nvm_allocator == NULL) {
    fprintf(stderr, "Failed to allocate memory for NVM Allocator.\n");
    return NULL;
  }

  // TODO(): 使用内存模拟
  if (nvm_address == NULL) {
    nvm_address = calloc(1, nvm_length);
  } else {
    memset(nvm_address, 0, nvm_length);
  }

  nvm_allocator->base_address = nvm_address;
  nvm_allocator->total_size = nvm_length;
  nvm_allocator->current_offset = 0;
  nvm_allocator->valid = true;

  return nvm_allocator;
}

void FreeNvmAllocator(NvmAllocator *this) {
  if (this == NULL || this->valid == false) {
    fprintf(stderr, "NVM Allocator is not initialized or invalid.\n");
    return;
  }

  free(this->base_address);  // TODO(): 释放模拟内存
  free(this);
}

uint64_t NvmCurrentOffset(NvmAllocator *this) { return this->current_offset; };

void *NvmAlloc(NvmAllocator *this, size_t size) {
  if (this == NULL || this->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return NULL;
  }
  if (this->current_offset + size > this->total_size) {
    fprintf(stderr, "NVM allocation failed: Insufficient space.\n");
    return NULL;
  }

  void *allocated_address = this->base_address + this->current_offset;
  this->current_offset += size;

  return allocated_address;
}

void NvmClear(NvmAllocator *this) {
  if (this == NULL || this->valid == false) {
    fprintf(stderr, "NVM Allocator is not initialized or invalid.\n");
    return;
  }

  memset(this->base_address, 0, this->total_size);
  this->current_offset = 0;
}

size_t PtrToOffset(NvmAllocator *this, void *ptr) {
  if (this == NULL || this->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return 0;
  }

  return (char *)ptr - (char *)this->base_address;
}

void *OffsetToPtr(NvmAllocator *this, size_t offset) {
  if (this == NULL || this->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return NULL;
  }
  if (offset > this->total_size) {
    fprintf(stderr, "Invalid offset.\n");
    return NULL;
  }

  return (char *)this->base_address + offset;
}