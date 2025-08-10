#include "ssa.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

Ssa *InitSsa(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return NULL;
  }

  Ssa *ssa = NvmAlloc(nvm_allcoator, sizeof(Ssa));
  if (ssa == NULL) {
    return NULL;
  }
  ssa->ssa_array_ptr =
      NvmAlloc(nvm_allcoator, total_ssd_blocks * sizeof(SsaEntry));
  if (ssa->ssa_array_ptr == NULL) {
    return NULL;
  }
  ssa->size = total_ssd_blocks;

  return ssa;
}