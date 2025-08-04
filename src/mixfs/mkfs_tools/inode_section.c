#include "inode_section.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"

static InodeSection *g_inode_section = NULL;

// ****************************** Public API ******************************

// TODO():
// 1. 接收一段存放 inode 的内存区域起点
//    该内存区域的大小由 super_block_t 中的 block_size 字段提供
// 2. 调用 inode 的初始化函数
InodeSection *InitInodeSection(uint32_t size) {
  if (size == 0) {
    return NULL;
  }

  if (g_inode_section == NULL) {
    g_inode_section = NvmAlloc(sizeof(InodeSection));
    if (g_inode_section == NULL) {
      fprintf(stderr, "Failed to allocate memory for InodeSection.\n");
      return NULL;
    }

    // ? 此时申请一个根目录节点或是延后到挂载的时候
    g_inode_section->inode_area = NvmCurrentAddress();
    if (g_inode_section->inode_area == NULL) {
      return NULL;
    }

    g_inode_section->size = size;
  }

  return g_inode_section;
}