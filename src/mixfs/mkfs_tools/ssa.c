#include "ssa.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"

static Ssa *g_ssa = NULL;

// ****************************** Public API ******************************

Ssa *InitSsa(uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return NULL;
  }

  if (g_ssa == NULL) {
    g_ssa = NvmAlloc(sizeof(Ssa));
    if (g_ssa == NULL) {
      return NULL;
    }
    g_ssa->ssa_array_ptr = NvmAlloc(total_ssd_blocks * sizeof(SsaEntry));
    if (g_ssa->ssa_array_ptr == NULL) {
      return NULL;
    }
    g_ssa->size = total_ssd_blocks;
  }

  return g_ssa;
}