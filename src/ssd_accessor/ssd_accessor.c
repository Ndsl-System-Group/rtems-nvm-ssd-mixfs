#include "ssd_accessor.h"

#include <errno.h>
#include <malloc.h>
#include <rtems.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

SsdAccessor* g_ssd_accessor = NULL;

static const uint32_t kDefaultSsdLength = 256 * 1024 * 1024;
static const uint32_t kBlockSize = 4 * 1024;

// ****************************** Private API ******************************

void* BlkIdToVirtualAddress(SsdAccessor* this, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return NULL;
  }

  void* virtual_address = this->ssd_base_address + (blk_id * kBlockSize);
  return virtual_address;
}

uint32_t VirtualAddressToBlkId(SsdAccessor* this, void* virtual_address) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  uint32_t blk_id = (virtual_address - this->ssd_base_address) / kBlockSize;
  return blk_id;
}

// ****************************** Public API ******************************

int InitSsdAccessor(SsdAccessor* this, uint32_t ssd_length) {
  if (g_ssd_accessor == NULL || g_ssd_accessor->valid == false) {
    g_ssd_accessor = calloc(1, sizeof(SsdAccessor));
    if (g_ssd_accessor == NULL) {
      return -ENOMEM;
    }

    uint32_t final_ssd_length =
        (ssd_length == 0 ? kDefaultSsdLength : ssd_length);

    g_ssd_accessor->ssd_base_address = calloc(1, final_ssd_length);
    if (g_ssd_accessor->ssd_base_address == NULL) {
      return -ENOMEM;
    }
    g_ssd_accessor->ssd_length = final_ssd_length;
    g_ssd_accessor->max_blk_id = final_ssd_length / kBlockSize;

    g_ssd_accessor->valid = true;
  }
  this = g_ssd_accessor;

  return 0;
}

void DestorySsdAccessor(SsdAccessor* this) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  free(this->ssd_base_address);
  free(this);
  g_ssd_accessor = NULL;
}

int ReadSsd(SsdAccessor* this, void* buf, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  if (buf == NULL || blk_id >= this->max_blk_id) {
    printf("Unvalid buf or blk_id\n");
    return -EINVAL;
  }

  void* virtual_address = BlkIdToVirtualAddress(this, blk_id);

  memcpy(buf, virtual_address, kBlockSize);
  RTEMS_COMPILER_MEMORY_BARRIER();
  return kBlockSize;
}

int WriteSsd(SsdAccessor* this, void* buf, uint32_t blk_id) {
  if (this == NULL || this->valid == false) {
    printf("Unvalid SsdAccessor\n");
    return -EINVAL;
  }
  if (buf == NULL || blk_id >= this->max_blk_id) {
    printf("Unvalid buf or blk_id\n");
    return -EINVAL;
  }

  void* virtual_address = BlkIdToVirtualAddress(this, blk_id);
  RTEMS_COMPILER_MEMORY_BARRIER();
  memcpy(virtual_address, buf, kBlockSize);
  return kBlockSize;
}
