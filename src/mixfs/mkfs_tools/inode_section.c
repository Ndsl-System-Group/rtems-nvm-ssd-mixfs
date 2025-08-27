#include "inode_section.h"

#include <errno.h>
#include <malloc.h>

#include "nvm_allocator/nvm_allocator.h"
#include "root_dir.h"

// ****************************** Public API ******************************

InodeSection *InitInodeSection(NvmAllocator *nvm_allcoator, uint32_t size,
                               uintptr_t *root_dino_out) {
  if (size == 0) {
    return NULL;
  }

  InodeSection *inode_section = NvmAlloc(nvm_allcoator, sizeof(InodeSection));
  if (inode_section == NULL) {
    fprintf(stderr, "Failed to allocate memory for InodeSection.\n");
    return NULL;
  }

  inode_section->inode_area_offset = NvmCurrentOffset(nvm_allcoator);
  inode_section->size = size;

  mixfs_ino root_dino;
  int ret = MixfsCreateRootDir(nvm_allcoator, &root_dino);
  if (ret != 0) {
    fprintf(stderr, "Failed to create root node\n");
    return NULL;
  }

  *root_dino_out = root_dino;

  return inode_section;
}