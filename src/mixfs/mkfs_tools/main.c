#include <stdio.h>

#include "check_point.h"
#include "inode_section.h"
#include "nvm_allocator.h"
#include "sit.h"
#include "ssa.h"
#include "super_block.h"

// 正常格式化应提供 SSD 设备路径和 NVM 内存位置信息
// 这里直接假定解析后得到的信息（包括保留的 NVM 被映射后的地址）
static const uintptr_t kNvmBasePtr = 0x10000000;  // 假设 NVM 地址为 256MB
static const uintptr_t kSsdBasePtr = 0x20000000;  // 假设 SSD 地址为 512MB
static const size_t kOneMegabyte = 1024 * 1024;
static const size_t kPhysicalNvmSize = 256 * kOneMegabyte;
static const size_t kPhysicalSsdSize = 512 * kOneMegabyte;

int main() {
  int ret;
  int total_ssd_blocks = kPhysicalSsdSize / kSsdBlockSize;
  void *nvm_base_ptr =
      (void *)kNvmBasePtr;  // NOLINT(performance-no-int-to-ptr)

  ret = InitNvmAllocator(nvm_base_ptr, kPhysicalNvmSize);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize NVM: %d\n", ret);
    goto fail_init_nvm;
  }

  CheckPoint *check_point_ptr = NULL;
  ret = InitCheckPoint(check_point_ptr);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize CheckPoint: %d\n", ret);
    goto fail_all;
  }

  Sit *sit_ptr = NULL;
  ret = InitSit(sit_ptr, total_ssd_blocks);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize SIT: %d\n", ret);
    goto fail_all;
  }

  Ssa *ssa_ptr = NULL;
  ret = InitSsa(ssa_ptr, total_ssd_blocks);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize SSA: %d\n", ret);
    goto fail_all;
  }

  InodeSection *inode_section_ptr = NULL;
  ret = InitInodeSection(inode_section_ptr, total_ssd_blocks);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize InodeSection: %d\n", ret);
    goto fail_all;
  }

  uint32_t check_point_offset = PtrToOffset(check_point_ptr);
  uint32_t sit_offset = PtrToOffset(sit_ptr);
  uint32_t ssa_offset = PtrToOffset(ssa_ptr);
  uint32_t inode_section_offset = PtrToOffset(inode_section_ptr);
  SuperBlock *super_block_ptr = NULL;
  ret = InitSuperBlock(super_block_ptr, total_ssd_blocks, check_point_offset,
                       sit_offset, ssa_offset, inode_section_offset);
  if (ret != 0) {
    fprintf(stderr, "Failed to initialize super block: %d\n", ret);
    goto fail_all;
  }

  return 0;

fail_all:
  NvmClear();
  FreeNvmAllocator();
fail_init_nvm:
  return ret;
}