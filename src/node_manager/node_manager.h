#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "node/inode.h"
#include "nvm_malloc/include/NvmAllocator.h"

typedef struct NodeManager {
  bool valid;
} NodeManager;

NodeManager* InitNodeManager();

void DestoryNodeManager(NodeManager* this);

mixfs_dinode_t* AllocDirNode();

mixfs_finode_t* AllocFileNode();

void FreeDirNode(mixfs_dinode_t* dir_node_ptr);

void FreeFileNode(mixfs_finode_t* file_node_ptr);