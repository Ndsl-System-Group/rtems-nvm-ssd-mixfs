#include "super_block.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "const_def.h"
#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

SuperBlock *AllocSuperBlock(NvmAllocator *nvm_allcoator) {
  SuperBlock *super_block = NvmAlloc(nvm_allcoator, kNvmBlockSize);
  if (super_block == NULL) {
    fprintf(stderr, "Failed to allocate memory for SuperBlock.\n");
    return NULL;
  }

  return super_block;
}

int InitSuperBlock(SuperBlock *this, uint32_t ssd_total_blocks,
                   uint32_t check_point_offset, uint32_t sit_offset,
                   uint32_t ssa_offset, uint32_t inode_section_offset) {
  if (this == NULL) {
    printf("SuperBlock haven't inititial!\n");
    return -EINVAL;
  }

  this->magic = kSuperBlockMagic;

  this->ssd_total_blocks = ssd_total_blocks;
  this->ssd_free_blocks = ssd_total_blocks;
  this->ssd_block_size = kSsdBlockSize;

  // 第一个节点的位置
  this->root_inode = inode_section_offset;

  this->check_point_offset = check_point_offset;
  this->sit_offset = sit_offset;
  this->ssa_offset = ssa_offset;
  this->inode_section_offset = inode_section_offset;

  rtems_recursive_mutex_init(&this->lock, "nvm_super_block_lock");

  return 0;
}
