#include <stdio.h>

#include "check_point.h"
#include "const_def.h"
#include "inode_section.h"
#include "nvm_allocator/nvm_allocator.h"
#include "sit.h"
#include "ssa.h"
#include "super_block.h"

// ****************************** Private API ******************************

static void PrintSuperBlockDetails(const SuperBlock *sb) {
  if (sb == NULL) {
    printf("SuperBlock pointer is NULL. Cannot print details.\n");
    return;
  }

  printf("\n--- SuperBlock Contents Verification ---\n");
  printf("--------------------------------------------------\n");
  // **修正**: 字段重命名为 'magic'
  printf("%-24s: 0x%08x\n", "Magic", sb->magic);
  printf("%-24s: %u\n", "Root Inode Number", sb->root_inode);
  printf("--------------------------------------------------\n");
  printf("SSD Geometry:\n");
  printf("%-24s: %u\n", "SSD Total Blocks", sb->ssd_total_blocks);
  // **新增**: 打印 ssd_free_blocks
  printf("%-24s: %u\n", "SSD Free Blocks", sb->ssd_free_blocks);
  printf("%-24s: %u bytes\n", "SSD Block Size", sb->ssd_block_size);
  printf("--------------------------------------------------\n");
  printf("NVM Metadata Offsets:\n");
  printf("%-24s: 0x%08x (%u)\n", "CheckPoint Offset", sb->check_point_offset,
         sb->check_point_offset);
  printf("%-24s: 0x%08x (%u)\n", "SIT Offset", sb->sit_offset, sb->sit_offset);
  printf("%-24s: 0x%08x (%u)\n", "SSA Offset", sb->ssa_offset, sb->ssa_offset);
  printf("%-24s: 0x%08x (%u)\n", "Inode Section Offset",
         sb->inode_section_offset, sb->inode_section_offset);
  printf("--------------------------------------------------\n");
  printf("%-24s: %s\n", "Safety Info (Clean Mount)",
         sb->safety_info ? "Yes" : "No");
  // **原则**: 'lock' 是一个非持久化的运行时状态，不应在验证NVM镜像时打印。
  printf("--------------------------------------------------\n");
  printf("\n");
}

// ****************************** Public API ******************************

int MixFsFormat(void *nvm_base_ptr, size_t nvm_length) {  // TODO(): 先传入
  int total_ssd_blocks = kSsdLength / kSsdBlockSize;

  NvmAllocator *nvm_allocator = InitNvmAllocator(nvm_base_ptr, nvm_length);
  if (nvm_allocator == NULL) {
    fprintf(stderr, "Failed to initialize NvmAllocator\n");
    goto fail_all;
  }

  SuperBlock *super_block_ptr = AllocSuperBlock(nvm_allocator);
  if (super_block_ptr == NULL) {
    fprintf(stderr, "Failed to alloc SuperBlock\n");
    goto fail_all;
  }

  CheckPoint *check_point_ptr = InitCheckPoint(nvm_allocator);
  if (check_point_ptr == NULL) {
    fprintf(stderr, "Failed to initialize CheckPoint\n");
    goto fail_all;
  }

  Sit *sit_ptr = InitSit(nvm_allocator, total_ssd_blocks);
  if (sit_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SIT\n");
    goto fail_all;
  }

  Ssa *ssa_ptr = InitSsa(nvm_allocator, total_ssd_blocks);
  if (ssa_ptr == NULL) {
    fprintf(stderr, "Failed to initialize SSA\n");
    goto fail_all;
  }

  InodeSection *inode_section_ptr =
      InitInodeSection(nvm_allocator, total_ssd_blocks);
  if (inode_section_ptr == NULL) {
    fprintf(stderr, "Failed to initialize InodeSection\n");
    goto fail_all;
  }

  uint32_t check_point_offset = PtrToOffset(nvm_allocator, check_point_ptr);
  uint32_t sit_offset = PtrToOffset(nvm_allocator, sit_ptr);
  uint32_t ssa_offset = PtrToOffset(nvm_allocator, ssa_ptr);
  uint32_t inode_section_offset = PtrToOffset(nvm_allocator, inode_section_ptr);
  int ret =
      InitSuperBlock(super_block_ptr, total_ssd_blocks, check_point_offset,
                     sit_offset, ssa_offset, inode_section_offset);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize super block\n");
    goto fail_all;
  }

  RTEMS_COMPILER_MEMORY_BARRIER();

  PrintSuperBlockDetails(super_block_ptr);

  return 0;

fail_all:
  NvmClear(nvm_allocator);
  FreeNvmAllocator(nvm_allocator);
  return ret;
}