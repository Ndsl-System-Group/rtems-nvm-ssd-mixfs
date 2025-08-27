#include <stdio.h>

#include "check_point.h"
#include "const_def.h"
#include "inode_section.h"
#include "nvm_allocator/nvm_allocator.h"
#include "sit.h"
#include "ssa.h"
#include "super_block.h"

// ****************************** Private API ******************************
// **原则**: 日志不仅要显示值，还要揭示其在系统中的上下文。
// 因此，我们添加了计算出的地址和范围，以辅助调试内存布局。
void PrintSuperBlockDetails(const SuperBlock *sb, const void *nvm_base_ptr) {
  if (sb == NULL) {
    printf("SuperBlock pointer is NULL. Cannot print details.\n");
    return;
  }
  if (nvm_base_ptr == NULL) {
    printf("NVM base pointer is NULL. Cannot calculate absolute addresses.\n");
    return;
  }

  uintptr_t base_addr = (uintptr_t)nvm_base_ptr;

  printf("\n.------------------------------------------------.\n");
  printf("|         SuperBlock Contents Verification       |\n");
  printf("+------------------------------------------------+\n");
  printf("| %-22s | 0x%08x         |\n", "Magic", sb->magic);
  printf("| %-22s | %-18u |\n", "Root Inode Number", sb->root_inode_offset);
  printf("+------------------------------------------------+\n");
  printf("| SSD Geometry                                   |\n");
  printf("+------------------------------------------------+\n");
  printf("| %-22s | %-18u |\n", "SSD Total Blocks", sb->ssd_total_blocks);
  printf("| %-22s | %-18u |\n", "SSD Free Blocks", sb->ssd_free_blocks);
  printf("| %-22s | %-18u |\n", "SSD Block Size", sb->ssd_block_size);
  printf("+------------------------------------------------+\n");
  printf("| NVM Metadata Layout (Base: 0x%lx)      |\n", base_addr);
  printf("+------------------------+----------+------------+\n");
  printf("| Component              | Offset   | Address    |\n");
  printf("+------------------------+----------+------------+\n");
  printf("| CheckPoint             | 0x%06x | 0x%lx |\n",
         sb->check_point_offset, base_addr + sb->check_point_offset);
  printf("| SIT                    | 0x%06x | 0x%lx |\n", sb->sit_offset,
         base_addr + sb->sit_offset);
  printf("| SSA                    | 0x%06x | 0x%lx |\n", sb->ssa_offset,
         base_addr + sb->ssa_offset);
  printf("| Inode Section          | 0x%06x | 0x%lx |\n",
         sb->inode_section_offset, base_addr + sb->inode_section_offset);
  printf("+------------------------+----------+------------+\n");
  printf("| %-22s | %-18s |\n", "Safety Info (Clean)",
         sb->safety_info ? "Yes" : "No");
  printf("'------------------------------------------------'\n\n");
}

// **原则**: 验证必须独立于被测过程。此函数模拟`mount`操作，
// 它只信任 NVM 介质上的数据，不信任任何来自`format`过程的运行时状态。
bool VerifyFormattedNvmImage(const void *nvm_base_ptr, size_t nvm_length) {
  printf("\n--- Starting NVM Image Verification ---\n");

  // 1. 验证 SuperBlock
  // SuperBlock 必须位于 NVM 的起始位置。
  if (nvm_length < sizeof(SuperBlock)) {
    fprintf(stderr,
            "[FAIL] NVM length (%zu) is smaller than SuperBlock size (%zu).\n",
            nvm_length, sizeof(SuperBlock));
    return false;
  }
  const SuperBlock *sb = (const SuperBlock *)nvm_base_ptr;

  // 1a. 检查 Magic Number
  // 这是最基本的文件系统识别符。
  if (sb->magic !=
      kSuperBlockMagic) {  // 假设你的 const_def.h 中有 kSuperBlockMagic
    fprintf(stderr,
            "[FAIL] Invalid magic number. Expected: 0x%08x, Found: 0x%08x\n",
            kSuperBlockMagic, sb->magic);
    return false;
  }
  printf("[PASS] Magic number is correct (0x%08x).\n", sb->magic);

  // 1b. 检查元数据偏移量是否在 NVM 边界内
  // 这是保证文件系统不会越界访问的关键。
  uintptr_t base_addr = (uintptr_t)nvm_base_ptr;
  uint32_t max_offset = sb->check_point_offset;
  if (sb->sit_offset > max_offset) max_offset = sb->sit_offset;
  if (sb->ssa_offset > max_offset) max_offset = sb->ssa_offset;
  if (sb->inode_section_offset > max_offset)
    max_offset = sb->inode_section_offset;

  // 我们需要估算最大偏移量所指向的结构的末尾是否越界，这里简化为检查偏移量本身。
  // 一个更完整的检查需要知道每个结构的大小。
  if (max_offset >= nvm_length) {
    fprintf(stderr,
            "[FAIL] A metadata offset (max: 0x%x) points outside of NVM "
            "boundaries (size: 0x%zx).\n",
            max_offset, nvm_length);
    return false;
  }
  printf("[PASS] All metadata offsets are within NVM boundaries.\n");

  // 2. 根据 SuperBlock 中的偏移量，找到并验证其他元数据结构的初始状态
  // 这里我们只做基本的存在性检查和初始值检查。

  // 2a. 验证 CheckPoint
  const CheckPoint *cp =
      (const CheckPoint *)((uintptr_t)nvm_base_ptr + sb->check_point_offset);
  // TODO: 检查 CheckPoint 的初始状态，例如，所有字段应为0或默认值。
  printf(
      "[INFO] CheckPoint located at offset 0x%x. Initial state verification "
      "needed.\n",
      sb->check_point_offset);

  // 2b. 验证 SIT (Segment Information Table)
  const Sit *sit = (const Sit *)((uintptr_t)nvm_base_ptr + sb->sit_offset);
  // TODO: 检查 SIT 的初始状态。格式化后，所有段（segment）都应该是空的，
  // VBN（Virtual Block Number）应该都无效。
  printf(
      "[INFO] SIT located at offset 0x%x. Initial state verification needed.\n",
      sb->sit_offset);

  // 2c. 验证 SSA (Segment Summary Area)
  const Ssa *ssa = (const Ssa *)((uintptr_t)nvm_base_ptr + sb->ssa_offset);
  // TODO: 检查 SSA 的初始状态。格式化后，所有条目都应该是空的。
  printf(
      "[INFO] SSA located at offset 0x%x. Initial state verification needed.\n",
      sb->ssa_offset);

  // 2d. 验证 Inode Section 和 Root Inode
  const InodeSection *is = (const InodeSection *)((uintptr_t)nvm_base_ptr +
                                                  sb->inode_section_offset);

  const mixfs_dinode_t *root_inode =
      (const mixfs_dinode_t *)((uintptr_t)nvm_base_ptr + sb->root_inode_offset);
  const mixfs_inode_head_t *root_inode_head =
      MIXFS_GET_INODE_HEAD_PTR(root_inode);  // 假设你有这样的宏

  // 4a. 验证类型是否为目录
  if ((root_inode_head->mode & S_IFMT) != S_IFDIR) {
    fprintf(stderr, "[FAIL] Root inode type is not S_IFDIR.\n");
    return false;
  }
  printf("[PASS] Root inode type is correctly set to Directory.\n");

  // 4b. 验证链接数是否为 2
  if (root_inode_head->links != 2) {
    fprintf(stderr, "[FAIL] Root inode link count should be 2, but it is %u.\n",
            root_inode_head->links);
    return false;
  }
  printf("[PASS] Root inode link count is correctly set to 2.\n");

  printf(
      "[INFO] Inode Section at 0x%x, Root Inode at 0x%x. Initial state "
      "verification needed.\n",
      sb->inode_section_offset, sb->root_inode_offset);

  printf("--- NVM Image Verification Finished Successfully ---\n");
  return true;
}

// ****************************** Public API ******************************

int MixFsFormat(void *nvm_base_ptr, size_t nvm_length) {  // TODO(): 先传入
  int total_ssd_blocks = kSsdLength / kSsdBlockSize;
  int ret = -1;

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

  uintptr_t root_dino;

  InodeSection *inode_section_ptr =
      InitInodeSection(nvm_allocator, total_ssd_blocks, &root_dino);
  if (inode_section_ptr == NULL) {
    fprintf(stderr, "Failed to initialize InodeSection\n");
    goto fail_all;
  }
  void *root_inode_ptr = (void *)root_dino;

  uint32_t check_point_offset = PtrToOffset(nvm_allocator, check_point_ptr);
  uint32_t sit_offset = PtrToOffset(nvm_allocator, sit_ptr);
  uint32_t ssa_offset = PtrToOffset(nvm_allocator, ssa_ptr);
  uint32_t inode_section_offset = PtrToOffset(nvm_allocator, inode_section_ptr);
  uint32_t root_inode_offset = PtrToOffset(nvm_allocator, root_inode_ptr);
  ret = InitSuperBlock(super_block_ptr, total_ssd_blocks, root_inode_offset,
                       check_point_offset, sit_offset, ssa_offset,
                       inode_section_offset);

  if (ret != 0) {
    fprintf(stderr, "Failed to initialize super block\n");
    goto fail_all;
  }

  RTEMS_COMPILER_MEMORY_BARRIER();

  PrintSuperBlockDetails(super_block_ptr, nvm_base_ptr);
  VerifyFormattedNvmImage(nvm_base_ptr, kNvmLength);

  return 0;

fail_all:
  NvmClear(nvm_allocator);
  FreeNvmAllocator(nvm_allocator);
  return ret;
}
