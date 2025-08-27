#pragma once

#include <malloc.h>
#include <rtems/thread.h>
#include <stddef.h>
#include <stdint.h>

#include "nvm_allocator/nvm_allocator.h"

static const uint32_t kSuperBlockMagic = 0x12345678;

typedef struct SuperBlock {
  uint32_t magic;

  uint32_t ssd_total_blocks;
  uint32_t ssd_free_blocks;
  uint32_t ssd_block_size;

  uint32_t root_inode_offset;

  uint32_t check_point_offset;
  uint32_t sit_offset;
  uint32_t ssa_offset;
  uint32_t inode_section_offset;

  bool safety_info;

  rtems_recursive_mutex lock;
} SuperBlock;

// ****************************** Public API ******************************

SuperBlock *AllocSuperBlock(NvmAllocator *nvm_allcoator);

int InitSuperBlock(SuperBlock *this, uint32_t ssd_total_blocks,
                   uint32_t root_inode, uint32_t check_point_offset,
                   uint32_t sit_offset, uint32_t ssa_offset,
                   uint32_t inode_section_offset);
