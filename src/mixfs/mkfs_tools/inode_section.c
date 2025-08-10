#include "inode_section.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

InodeSection *InitInodeSection(NvmAllocator *nvm_allcoator, uint32_t size) {
  if (size == 0) {
    return NULL;
  }

  InodeSection *inode_section = NvmAlloc(nvm_allcoator, sizeof(InodeSection));
  if (inode_section == NULL) {
    fprintf(stderr, "Failed to allocate memory for InodeSection.\n");
    return NULL;
  }

  // ? 此时申请一个根目录节点或是延后到挂载的时候
  inode_section->inode_area = NvmCurrentAddress(nvm_allcoator);
  if (inode_section->inode_area == NULL) {
    return NULL;
  }

  inode_section->size = size;

  return inode_section;
}