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

  node_manager->nvm_allocator = nvm_allocator;
  node_manager->valid = true;
  return node_manager;
};

void DestoryNodeManager(NodeManager* this) {
  if (this == NULL || this->valid == false) {
    return;
  }
  free(this);
};

mixfs_dinode_t* AllocDirNode(NodeManager* this) {
  if (this == NULL || this->valid == false) {
    return NULL;
  }
  void* nvm_ptr = nvm_malloc(this->nvm_allocator, kDirNodeSize);
  return (mixfs_dinode_t*)nvm_ptr;
};

mixfs_finode_t* AllocFileNode(NodeManager* this) {
  if (this == NULL || this->valid == false) {
    return NULL;
  }
  void* nvm_ptr = nvm_malloc(this->nvm_allocator, kFileNodeSize);
  return (mixfs_finode_t*)nvm_ptr;
};

void FreeDirNode(NodeManager* this, mixfs_dinode_t* dir_node_ptr) {
  if (this == NULL || this->valid == false || dir_node_ptr == NULL) {
    return;
  }
  nvm_free(this->nvm_allocator, dir_node_ptr);
};

void FreeFileNode(NodeManager* this, mixfs_finode_t* file_node_ptr) {
  if (this == NULL || this->valid == false || file_node_ptr == NULL) {
    return;
  }
  nvm_free(this->nvm_allocator, file_node_ptr);
};