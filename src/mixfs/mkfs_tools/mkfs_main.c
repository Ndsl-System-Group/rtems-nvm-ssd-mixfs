#include <stdio.h>

#include "check_point.h"
#include "const_def.h"
#include "inode_section.h"
#include "nvm_allocator.h"
#include "sit.h"
#include "ssa.h"
#include "super_block.h"

int main() {
  int ret;
  int total_ssd_blocks = kSsdSize / kSsdBlockSize;
  void *nvm_base_ptr =
      (void *)kNvmBasePtr;  // NOLINT(performance-no-int-to-ptr)

  ret = InitNvmAllocator(nvm_base_ptr, kNvmSize);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize NVM: %d\n", ret);
    goto fail_all;
  }

  SuperBlock *super_block_ptr = AllocSuperBlock();
  if (super_block_ptr == NULL) {
    fprintf(stderr, "Failed to alloc SuperBlock\n");
    goto fail_all;
  }

  CheckPoint *check_point_ptr = InitCheckPoint();
  if (check_point_ptr == NULL) {
    fprintf(stderr, "Failed to initialize CheckPoint\n");
    goto fail_all;
  }

  Sit *sit_ptr = InitSit(total_ssd_blocks);
  if (sit_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SIT\n");
    goto fail_all;
  }

  Ssa *ssa_ptr = InitSsa(total_ssd_blocks);
  if (ssa_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SSA\n");
    goto fail_all;
  }

  InodeSection *inode_section_ptr = InitInodeSection(total_ssd_blocks);
  if (inode_section_ptr == NULL) {
    fprintf(stderr, "Failed to initialize InodeSection\n");
    goto fail_all;
  }

  uint32_t check_point_offset = PtrToOffset(check_point_ptr);
  uint32_t sit_offset = PtrToOffset(sit_ptr);
  uint32_t ssa_offset = PtrToOffset(ssa_ptr);
  uint32_t inode_section_offset = PtrToOffset(inode_section_ptr);
  super_block_ptr =
      InitSuperBlock(total_ssd_blocks, check_point_offset, sit_offset,
                     ssa_offset, inode_section_offset);
  if (super_block_ptr == NULL) {
    fprintf(stderr, "Failed to initialize super block\n");
    goto fail_all;
  }

  return 0;

fail_all:
  NvmClear();
  FreeNvmAllocator();
  return ret;
}