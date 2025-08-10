#pragma once
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>

#include "node/inode.h"

typedef struct InodeSection {
  mixfs_inode_head_t *inode_area;  // TODO(): uint8_t --> inode
  uint32_t size;
} InodeSection;

// ****************************** Public API ******************************

InodeSection *InitInodeSection(NvmAllocator *nvm_allcoator, uint32_t size);
