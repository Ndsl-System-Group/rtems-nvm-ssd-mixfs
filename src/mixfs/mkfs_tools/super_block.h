#pragma once

#include <malloc.h>
#include <rtems/thread.h>
#include <stddef.h>
#include <stdint.h>

static const uint32_t kSuperBlockMagic = 0x12345678;
static const uint32_t kSsdBlockSize = 4096;

typedef struct SuperBlock {
  uint32_t magic;
  uint32_t ssd_block_size;
  uint32_t ssd_total_blocks;
  uint32_t ssd_free_blocks;
  uint32_t root_inode;

  uint32_t check_point_offset;
  uint32_t sit_offset;
  uint32_t ssa_offset;
  uint32_t inode_section_offset;

  rtems_mutex lock;
} SuperBlock;

// ****************************** Public API ******************************

int AllocSuperBlock(SuperBlock *this);

int InitSuperBlock(SuperBlock *this, uint32_t total_blocks,
                   uint32_t check_point_offset, uint32_t sit_offset,
                   uint32_t ssa_offset, uint32_t inode_section_offset);
