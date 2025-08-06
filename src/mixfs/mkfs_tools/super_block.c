#include "super_block.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "const_def.h"
#include "nvm_allocator/nvm_allocator.h"

static SuperBlock *g_super_block = NULL;

// ****************************** Public API ******************************

SuperBlock *AllocSuperBlock(void) {
  if (g_super_block == NULL) {
    g_super_block = NvmAlloc(kNvmBlockSize);
    if (g_super_block == NULL) {
      fprintf(stderr, "Failed to allocate memory for SuperBlock.\n");
      return NULL;
    }
  }
  return g_super_block;
}

SuperBlock *InitSuperBlock(uint32_t total_ssd_blocks,
                           uint32_t check_point_offset, uint32_t sit_offset,
                           uint32_t ssa_offset, uint32_t inode_section_offset) {
  if (g_super_block == NULL) {
    printf("SuperBlock haven't inititial!\n");
    return NULL;
  }

  g_super_block->magic = kSuperBlockMagic;

  g_super_block->ssd_total_blocks = total_ssd_blocks;
  g_super_block->ssd_free_blocks = total_ssd_blocks;
  g_super_block->ssd_block_size = kSsdBlockSize;

  // 第一个节点的位置
  g_super_block->root_inode = inode_section_offset;

  g_super_block->check_point_offset = check_point_offset;
  g_super_block->sit_offset = sit_offset;
  g_super_block->ssa_offset = ssa_offset;
  g_super_block->inode_section_offset = inode_section_offset;

  rtems_recursive_mutex_init(&g_super_block->lock, "nvm_super_block_lock");

  return g_super_block;
}
