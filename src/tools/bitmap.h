#pragma once

// #include <rtems/thread.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct BitMap {
  uint64_t size;
  uint64_t word[];  //? 柔性数组
  // rtems_recursive_mutex lock;
} BitMap;

// ****************************** Public API ******************************

BitMap *AllocBitMap(NvmAllocator *nvm_allcoator, uint64_t size);

void DestroyBitMap(BitMap *this);

int SetBit(BitMap *this, uint64_t bit);

int ClearBit(BitMap *this, uint64_t bit);

int GetBit(BitMap *this, uint64_t bit);