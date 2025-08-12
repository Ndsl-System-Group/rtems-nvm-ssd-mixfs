#include "node_manager.h"

#include <malloc.h>

#include "nvm_malloc/NvmAllocator.h"

static const uint32_t kFileNodeSize = 1024;
static const uint32_t kDirNodeSize = 4096;

NodeManager* InitNodeManager(NvmAllocator* nvm_allocator) {
  if (nvm_allocator == NULL) {
    return NULL;
  }
  NodeManager* node_manager = calloc(1, sizeof(NodeManager));
  if (node_manager == NULL) {
    return NULL;
  }

  node_manager->valid = true;
  return node_manager;
};

void DestoryNodeManager(NodeManager* this) {
  if (this == NULL || this->valid == false) {
    return;
  }
  free(this);
};

mixfs_dinode_t* AllocDirNode() {
  void* nvm_ptr = nvm_malloc(kDirNodeSize);
  return (mixfs_dinode_t*)nvm_ptr;
};

mixfs_finode_t* AllocFileNode() {
  void* nvm_ptr = nvm_malloc(kFileNodeSize);
  return (mixfs_finode_t*)nvm_ptr;
};

void FreeDirNode(mixfs_dinode_t* dir_node_ptr) {
  if (dir_node_ptr == NULL) {
    return;
  }
  nvm_free(dir_node_ptr);
};

void FreeFileNode(NodeManager* this, mixfs_finode_t* file_node_ptr) {
  if (file_node_ptr == NULL) {
    return;
  }
  nvm_free(file_node_ptr);
};