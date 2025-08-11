#pragma once

// #include <rtems/thread.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct BitMap {
  uint32_t *word;
  uint64_t size;
  uint8_t bits_per_word;
  // rtems_recursive_mutex lock;
} BitMap;

// ****************************** Public API ******************************

BitMap *AllocBitMap(uint64_t size);

BitMap *InitBitMapInNvm(NvmAllocator *nvm_allcoator, uint64_t size);

void DestroyBitMap(BitMap *this);

int SetBit(BitMap *this, uint64_t bit);

int ClearBit(BitMap *this, uint64_t bit);

int GetBit(BitMap *this, uint64_t bit);