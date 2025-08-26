#include <stdio.h>

#include "check_point.h"
#include "const_def.h"
#include "inode_section.h"
#include "nvm_allocator/nvm_allocator.h"
#include "sit.h"
#include "ssa.h"
#include "super_block.h"

int main() {
  int total_ssd_blocks = kSsdLength / kSsdBlockSize;
  void *nvm_base_ptr =
      (void *)kNvmBasePtr;  // NOLINT(performance-no-int-to-ptr)

  NvmAllocator *nvm_allcoator = InitNvmAllocator(nvm_base_ptr, kNvmLength);
  if (nvm_allcoator == NULL) {
    fprintf(stderr, "Failed to initialize NvmAllocator\n");
    goto fail_all;
  }

  SuperBlock *super_block_ptr = AllocSuperBlock(nvm_allcoator);
  if (super_block_ptr == NULL) {
    fprintf(stderr, "Failed to alloc SuperBlock\n");
    goto fail_all;
  }

  CheckPoint *check_point_ptr = InitCheckPoint(nvm_allcoator);
  if (check_point_ptr == NULL) {
    fprintf(stderr, "Failed to initialize CheckPoint\n");
    goto fail_all;
  }

  Sit *sit_ptr = InitSit(nvm_allcoator, total_ssd_blocks);
  if (sit_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SIT\n");
    goto fail_all;
  }

  Ssa *ssa_ptr = InitSsa(nvm_allcoator, total_ssd_blocks);
  if (ssa_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SSA\n");
    goto fail_all;
  }

  InodeSection *inode_section_ptr =
      InitInodeSection(nvm_allcoator, total_ssd_blocks);
  if (inode_section_ptr == NULL) {
    fprintf(stderr, "Failed to initialize InodeSection\n");
    goto fail_all;
  }

  uint32_t check_point_offset = PtrToOffset(nvm_allcoator, check_point_ptr);
  uint32_t sit_offset = PtrToOffset(nvm_allcoator, sit_ptr);
  uint32_t ssa_offset = PtrToOffset(nvm_allcoator, ssa_ptr);
  uint32_t inode_section_offset = PtrToOffset(nvm_allcoator, inode_section_ptr);
  int ret =
      InitSuperBlock(super_block_ptr, total_ssd_blocks, check_point_offset,
                     sit_offset, ssa_offset, inode_section_offset);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize super block\n");
    goto fail_all;
  }

  RTEMS_COMPILER_MEMORY_BARRIER();

  return 0;

fail_all:
  NvmClear(nvm_allcoator);
  FreeNvmAllocator(nvm_allcoator);
  return ret;
}