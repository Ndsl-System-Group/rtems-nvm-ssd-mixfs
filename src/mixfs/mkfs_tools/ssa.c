#include "ssa.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

Ssa *InitSsa(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return NULL;
  }

  size_t total_alloc_size = sizeof(Ssa) + (total_ssd_blocks * sizeof(SsaEntry));

  Ssa *ssa = NULL;
  if (nvm_allcoator == NULL) {
    ssa = calloc(1, total_alloc_size);
  } else {
    ssa = NvmAlloc(nvm_allcoator, total_alloc_size);
  }

  ssa->size = total_ssd_blocks;

  return ssa;
}