#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "node/inode.h"
#include "nvm_malloc/NvmAllocator.h"

typedef struct NodeManager {
  bool valid;
  NvmAllocator* nvm_allocator;
} NodeManager;

NodeManager* InitNodeManager(NvmAllocator* nvm_allocator);

void DestoryNodeManager(NodeManager* this);

mixfs_dinode_t* AllocDirNode(NodeManager* this);

mixfs_finode_t* AllocFileNode(NodeManager* this);

void FreeDirNode(NodeManager* this, mixfs_dinode_t* dir_node_ptr);

void FreeFileNode(NodeManager* this, mixfs_finode_t* file_node_ptr);