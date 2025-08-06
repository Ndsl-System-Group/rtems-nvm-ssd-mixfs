#include "sit.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "nvm_allocator/nvm_allocator.h"

static Sit *g_sit = NULL;

// ****************************** Public API ******************************

Sit *InitSit(uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return NULL;
  }

  if (g_sit == NULL) {
    g_sit = NvmAlloc(sizeof(Sit));
    if (g_sit == NULL) {
      return NULL;
    }
    g_sit->bit_map = InitBitMapInNvm(total_ssd_blocks);
    if (g_sit->bit_map == NULL) {
      return NULL;
    }

    g_sit->size = total_ssd_blocks;
  }

  return g_sit;
}

// ****************************** Private API ******************************