#include "inode_section.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator.h"

static InodeSection *g_inode_section = NULL;

// ****************************** Public API ******************************

// TODO():
// 1. 接收一段存放 inode 的内存区域起点
//    该内存区域的大小由 super_block_t 中的 block_size 字段提供
// 2. 调用 inode 的初始化函数
int InitInodeSection(InodeSection *this, uint32_t size) {
  if (size == 0) {
    return -EINVAL;
  }

  if (g_inode_section == NULL) {
    g_inode_section = NvmAlloc(sizeof(InodeSection));
    if (g_inode_section == NULL) {
      fprintf(stderr, "Failed to allocate memory for InodeSection.\n");
      return -ENOMEM;
    }

    g_inode_section->inode_area =
        NvmAlloc(size * sizeof(uint8_t));  // TODO(): uint8_t --> inode
    if (g_inode_section->inode_area == NULL) {
      return -ENOMEM;
    }

    g_inode_section->size = size;
  }

  this = g_inode_section;

  return 0;
}