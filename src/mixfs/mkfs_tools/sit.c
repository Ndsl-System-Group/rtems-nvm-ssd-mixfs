#include "sit.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

Sit *InitSit(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return NULL;
  }

  Sit *sit = NvmAlloc(nvm_allcoator, sizeof(Sit));
  if (sit == NULL) {
    return NULL;
  }
  BitMap *bit_map = AllocBitMap(nvm_allcoator, total_ssd_blocks);
  if (bit_map == NULL) {
    return NULL;
  }
  sit->bit_map_offset = PtrToOffset(nvm_allcoator, bit_map);

  sit->size = total_ssd_blocks;

  return sit;
}

// ****************************** Private API ******************************