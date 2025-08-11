#include "bitmap.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

#include "mixfs/mkfs_tools/nvm_allocator/nvm_allocator.h"

// ****************************** Private API ******************************

inline uint64_t WordIndex(uint64_t bit) { return bit / kBitsPerWord; };
inline uint8_t BitOffset(uint64_t bit) { return bit % kBitsPerWord; };

// ****************************** Public API ******************************

BitMap *AllocBitMap(NvmAllocator *nvm_allcoator, uint64_t size) {
  if (size == 0) {
    return NULL;
  }

  const uint64_t word_count = (size + kBitsPerWord - 1) / kBitsPerWord;
  size_t total_alloc_size = sizeof(BitMap) + (word_count * sizeof(uint64_t));

  BitMap *bit_map = NULL;
  if (nvm_allcoator == NULL) {
    bit_map = calloc(1, total_alloc_size);
  } else {
    bit_map = NvmAlloc(nvm_allcoator, total_alloc_size);
  }
  if (bit_map == NULL) {
    free(bit_map);
    return NULL;
  }

  bit_map->size = size;

  return bit_map;
}

void DestroyBitMap(BitMap *this) {
  if (this == NULL) {
    return;
  }

  free(this);
}

int SetBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = WordIndex(bit);
  uint8_t bit_offset = BitOffset(bit);

  this->word[word_index] |= (1UL << bit_offset);
  return 0;
}

int ClearBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = WordIndex(bit);
  uint8_t bit_offset = BitOffset(bit);

  this->word[word_index] &= ~(1UL << bit_offset);
  return 0;
}

int GetBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = WordIndex(bit);
  uint8_t bit_offset = BitOffset(bit);

  return (this->word[word_index] & (1UL << bit_offset)) != 0;
}

uint64_t GetWord(BitMap *this, uint8_t word_index) {
  if (this == NULL || (word_index + 1) * kBitsPerWord > this->size) {
    return 0;
  }

  return this->word[word_index];
};

uint64_t GetBitMapSize(BitMap *this) {
  if (this == NULL) {
    return 0;
  }

  return this->size;
};