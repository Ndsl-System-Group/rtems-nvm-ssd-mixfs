#pragma once
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>

// #include "inode.h" // TODO: 需要 inode 的信息

typedef struct InodeSection {
  uint8_t *inode_area;  // TODO(): uint8_t --> inode
  uint32_t size;
} InodeSection;

// ****************************** Public API ******************************

int InitInodeSection(InodeSection *this, uint32_t size);
