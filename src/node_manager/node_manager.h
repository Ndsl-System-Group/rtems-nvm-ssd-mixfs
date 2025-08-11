#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "node/inode.h"

/**
 * * 节点 ID 应该是 NVM 上的偏移量。
 * TODO(): 偏移量和线性地址的转换由访问器来负责？
 *
 * 目前先直接用线性地址。
 */

typedef struct NodeManager {
  bool valid;
} NodeManager;

NodeManager* AllocNodeIDManager(void);

void DestoryNodeIDManager(NodeManager* this);

mixfs_dinode_t* AllocDirNode(void);

mixfs_finode_t* AllocFileNode(void);

void FreeDirNode(mixfs_dinode_t* dir_node_ptr);

void FreeFileNode(mixfs_finode_t* file_node_ptr);