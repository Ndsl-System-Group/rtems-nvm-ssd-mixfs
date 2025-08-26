#pragma once

// #include <rtems/thread.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>

#include "mixfs/mkfs_tools/nvm_allocator/nvm_allocator.h"

typedef struct BitMap {
  uint64_t size;
  uint64_t word[];  //? 柔性数组
  // rtems_recursive_mutex lock;
} BitMap;

const static uint8_t kBitsPerWord = sizeof(uint64_t) * CHAR_BIT;

// ****************************** Public API ******************************

BitMap *AllocBitMap(NvmAllocator *nvm_allcoator, uint64_t size);

void DestroyBitMap(BitMap *this);

int SetBit(BitMap *this, uint64_t bit);

int ClearBit(BitMap *this, uint64_t bit);

int GetBit(BitMap *this, uint64_t bit);

uint64_t GetWord(BitMap *this, uint8_t word_index);

uint64_t GetBitMapSize(BitMap *this);