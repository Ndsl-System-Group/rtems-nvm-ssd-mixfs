#pragma once
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>

#include "node/inode.h"
#include "nvm_allocator/nvm_allocator.h"

typedef struct InodeSection {
  uint32_t size;
  uint64_t inode_area_offset;  // TODO(): uint8_t --> inode
} InodeSection;

// ****************************** Public API ******************************

InodeSection *InitInodeSection(NvmAllocator *nvm_allcoator, uint32_t size,
                               uintptr_t *root_dino_out);
