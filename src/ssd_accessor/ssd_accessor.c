#include "ssd_accessor.h"

#include <errno.h>
#include <malloc.h>
#include <rtems.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "const_def.h"

static SsdAccessor* g_ssd_accessor = NULL;

static const uint32_t kDefaultSsdLength = 256 * 1024 * 1024;

// ****************************** Private API ******************************

void* BlkIdToVirtualAddress(SsdAccessor* this, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return NULL;
  }

  void* virtual_address = this->ssd_base_address + (blk_id * kSsdBlockSize);
  return virtual_address;
}

uint32_t VirtualAddressToBlkId(SsdAccessor* this, void* virtual_address) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  uint32_t blk_id = (virtual_address - this->ssd_base_address) / kSsdBlockSize;
  return blk_id;
}

// ****************************** Public API ******************************

SsdAccessor* InitSsdAccessor(void* ssd_base_address, uint32_t ssd_length) {
  if (g_ssd_accessor == NULL || g_ssd_accessor->valid == false) {
    g_ssd_accessor = calloc(1, sizeof(SsdAccessor));
    if (g_ssd_accessor == NULL) {
      return NULL;
    }

    uint32_t final_ssd_length =
        (ssd_length == 0 ? kDefaultSsdLength : ssd_length);

    void* final_ssd_base_address = (ssd_base_address == NULL)
                                       ? calloc(1, final_ssd_length)
                                       : ssd_base_address;
    if (final_ssd_base_address == NULL) {
      return NULL;
    }
    g_ssd_accessor->ssd_base_address = final_ssd_base_address;
    g_ssd_accessor->ssd_length = final_ssd_length;
    g_ssd_accessor->ssd_block_num = final_ssd_length / kSsdBlockSize;

    g_ssd_accessor->valid = true;
  }

  return g_ssd_accessor;
}

void DestorySsdAccessor(SsdAccessor* this) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  free(this->ssd_base_address);
  this->valid = false;
  free(this);
  g_ssd_accessor = NULL;
}

int ReadSsd(SsdAccessor* this, void* buf, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  if (buf == NULL || blk_id >= this->ssd_block_num) {
    printf("Unvalid buf or blk_id\n");
    return -EINVAL;
  }

  void* virtual_address = BlkIdToVirtualAddress(this, blk_id);

  memcpy(buf, virtual_address, kSsdBlockSize);
  RTEMS_COMPILER_MEMORY_BARRIER();
  return kSsdBlockSize;
}

int WriteSsd(SsdAccessor* this, void* buf, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  if (buf == NULL || blk_id >= this->ssd_block_num) {
    printf("Unvalid buf or blk_id\n");
    return -EINVAL;
  }

  void* virtual_address = BlkIdToVirtualAddress(this, blk_id);
  RTEMS_COMPILER_MEMORY_BARRIER();
  memcpy(virtual_address, buf, kSsdBlockSize);
  return kSsdBlockSize;
}

uint32_t GetSsdLength(SsdAccessor* this) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }

  return this->ssd_length;
}

uint32_t GetSsdBlockNum(SsdAccessor* this) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }

  return this->ssd_block_num;
}