#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * * 节点 ID 应该是 NVM 上的偏移量。
 * TODO(): 偏移量和线性地址的转换由访问器来负责？
 *
 * 目前先直接用线性地址。
 */

typedef struct NodeIDManager {
  bool valid;
} NodeIDManager;

NodeIDManager* InitNodeIDManager(void);

void DestoryNodeIDManager(NodeIDManager* this);

uintptr_t AllocDirNodeID(void);

uintptr_t AllocFileNodeID(void);
