#include "super_block.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "nvm_allocator.h"

static SuperBlock *g_super_block = NULL;

// ****************************** Public API ******************************

int AllocSuperBlock(SuperBlock *this) {
  if (g_super_block == NULL) {
    g_super_block = NvmAlloc(sizeof(SuperBlock));
    if (g_super_block == NULL) {
      fprintf(stderr, "Failed to allocate memory for SuperBlock.\n");
      return -ENOMEM;
    }
  }
  this = g_super_block;
}

int InitSuperBlock(SuperBlock *this, uint32_t total_blocks,
                   uint32_t check_point_offset, uint32_t sit_offset,
                   uint32_t ssa_offset, uint32_t inode_section_offset) {
  if (g_super_block == NULL) {
    return -EINVAL;
  }

  g_super_block->magic = kSuperBlockMagic;
  g_super_block->ssd_block_size = kSsdBlockSize;
  g_super_block->ssd_total_blocks = total_blocks;
  g_super_block->ssd_free_blocks = total_blocks;
  g_super_block->root_inode = 2;
  g_super_block->check_point_offset = check_point_offset;
  g_super_block->sit_offset = sit_offset;
  g_super_block->ssa_offset = ssa_offset;
  g_super_block->inode_section_offset = inode_section_offset;

  return 0;
}
