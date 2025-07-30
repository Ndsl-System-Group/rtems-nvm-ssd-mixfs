#include "ssa.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator.h"

static Ssa *g_ssa = NULL;

// ****************************** Public API ******************************

int InitSsa(Ssa *this, uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return -EINVAL;
  }

  if (g_ssa == NULL) {
    g_ssa = NvmAlloc(sizeof(Ssa));
    if (g_ssa == NULL) {
      return -ENOMEM;
    }
    g_ssa->ssa_array_ptr = NvmAlloc(total_ssd_blocks * sizeof(SsaEntry));
    if (g_ssa->ssa_array_ptr == NULL) {
      return -ENOMEM;
    }
    g_ssa->size = total_ssd_blocks;
  }

  this = g_ssa;

  return 0;
}