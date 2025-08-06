#include "nvm_allocator.h"

#include <errno.h>
#include <malloc.h>
#include <memory.h>

static NvmAllocator *g_nvm_allocator = NULL;

// ****************************** Public API ******************************

// TODO(7.26): unsigned long, 外部传入负数时的溢出处理？
int InitNvmAllocator(void *nvm_address, size_t nvm_length) {
  if (nvm_length == 0) {
    fprintf(stderr, "Invalid NVM address or length.\n");
    return -EINVAL;
  }

  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    g_nvm_allocator = calloc(1, sizeof(NvmAllocator));
    if (g_nvm_allocator == NULL) {
      fprintf(stderr, "Failed to allocate memory for NVM Allocator.\n");
      return -ENOMEM;
    }

    if (nvm_address == NULL) {
      nvm_address = calloc(1, nvm_length);
    } else {
      memset(nvm_address, 0, nvm_length);
    }

    g_nvm_allocator->base_address = nvm_address;
    g_nvm_allocator->total_size = nvm_length;
    g_nvm_allocator->current_offset = 0;
    g_nvm_allocator->valid = true;
  }

  return 0;
}

void FreeNvmAllocator(void) {
  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    fprintf(stderr, "NVM Allocator is not initialized or invalid.\n");
    return;
  }

  free(g_nvm_allocator);
  g_nvm_allocator = NULL;
}

void *NvmCurrentAddress(void) {
  void *allocated_address =
      (char *)g_nvm_allocator->base_address + g_nvm_allocator->current_offset;

  return allocated_address;
};

void *NvmAlloc(size_t size) {
  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return NULL;
  }
  if (g_nvm_allocator->current_offset + size > g_nvm_allocator->total_size) {
    fprintf(stderr, "NVM allocation failed: Insufficient space.\n");
    return NULL;
  }

  void *allocated_address = NvmCurrentAddress();
  g_nvm_allocator->current_offset += size;

  return allocated_address;
}

void NvmClear(void) {
  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    fprintf(stderr, "NVM Allocator is not initialized or invalid.\n");
    return;
  }

  memset(g_nvm_allocator->base_address, 0, g_nvm_allocator->total_size);
  g_nvm_allocator->current_offset = 0;
}

// ****************************** Private API ******************************

size_t PtrToOffset(void *ptr) {
  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return 0;
  }

  return (char *)ptr - (char *)g_nvm_allocator->base_address;
}

void *OffsetToPtr(size_t offset) {
  if (g_nvm_allocator == NULL || g_nvm_allocator->valid == false) {
    fprintf(stderr, "NVM Allocator is not valid.\n");
    return NULL;
  }
  if (offset > g_nvm_allocator->total_size) {
    fprintf(stderr, "Invalid offset.\n");
    return NULL;
  }

  return (char *)g_nvm_allocator->base_address + offset;
}