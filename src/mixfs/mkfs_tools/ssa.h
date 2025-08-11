#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SsaEntry {
  bool valid;
  uint32_t inode_index;
  uint32_t offset_block_in_file;
} SsaEntry;

typedef struct Ssa {
  SsaEntry *ssa_array_ptr;  // SSA 下标是 SSD 块号
  uint32_t size;
} Ssa;

// ****************************** Public API ******************************

Ssa *InitSsa(NvmAllocator *nvm_allcoator, uint32_t total_ssd_blocks);
