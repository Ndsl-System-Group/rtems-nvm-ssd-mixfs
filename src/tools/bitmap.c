#include "bitmap.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

#include "mixfs/mkfs_tools/nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

/**
 * 关于 AllocBitMap 和 InitBitMapInNvm 差别只在于 NVM 还是 Dram。
 * （目前先简单实现） 避免代码重复的方案：
 * 1. 提供一个分配器的配置信息（但是 bitmap 是否应该关心分配器？）
 * 2. bitmap 提供一个 peek init 以及原地初始化的接口，
 * 让分配器提前知道要分配多少空间，再进行原地初始化
 */

BitMap *AllocBitMap(uint64_t size) {
  if (size == 0) {
    return NULL;
  }

  BitMap *bit_map = calloc(1, sizeof(BitMap));
  if (bit_map == NULL) {
    return NULL;
  }

  const uint8_t bits_per_word = sizeof(*bit_map->word) * CHAR_BIT;
  bit_map->bits_per_word = bits_per_word;

  const uint64_t word_count = (size + bits_per_word - 1) / bits_per_word;

  bit_map->word = calloc(word_count, sizeof(*bit_map->word));
  if (bit_map->word == NULL) {
    free(bit_map);
    return NULL;
  }

  bit_map->size = size;

  return bit_map;
}

BitMap *InitBitMapInNvm(NvmAllocator *nvm_allcoator, uint64_t size) {
  if (size == 0) {
    return NULL;
  }

  BitMap *bit_map = NvmAlloc(nvm_allcoator, sizeof(BitMap));
  if (bit_map == NULL) {
    return NULL;
  }

  const uint8_t bits_per_word = sizeof(*bit_map->word) * CHAR_BIT;
  bit_map->bits_per_word = bits_per_word;

  const uint64_t word_count = (size + bits_per_word - 1) / bits_per_word;

  bit_map->word = NvmAlloc(nvm_allcoator, word_count * sizeof(*bit_map->word));
  if (bit_map->word == NULL) {
    return NULL;
  }

  bit_map->size = size;

  return bit_map;
};

void DestroyBitMap(BitMap *this) {
  if (this == NULL) {
    return;
  }

  free(this->word);
  this->word = NULL;
  free(this);
}

int SetBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = bit / this->bits_per_word;
  uint8_t bit_offset = bit % this->bits_per_word;

  this->word[word_index] |= (1UL << bit_offset);
  return 0;
}

int ClearBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = bit / this->bits_per_word;
  uint8_t bit_offset = bit % this->bits_per_word;

  this->word[word_index] &= ~(1UL << bit_offset);
  return 0;
}

int GetBit(BitMap *this, uint64_t bit) {
  if (this == NULL || bit >= this->size) {
    return -EINVAL;
  }

  uint64_t word_index = bit / this->bits_per_word;
  uint8_t bit_offset = bit % this->bits_per_word;

  return (this->word[word_index] & (1UL << bit_offset)) != 0;
}
