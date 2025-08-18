#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct SsdAccessor {
  void* ssd_base_address;
  uint32_t ssd_length;
  uint32_t ssd_block_num;
  bool valid;
} SsdAccessor;

// TODO(): 写延迟，将写请求堆积一下（系统对块设备本来有没有这种优化？）

// ****************************** Public API ******************************

// ssd_length: 0 表示使用默认值 256 MB
SsdAccessor* InitSsdAccessor(void* ssd_base_address, uint32_t ssd_length);

void DestorySsdAccessor(SsdAccessor* this);

int ReadSsd(SsdAccessor* this, void* buf, uint32_t blk_id);

int WriteSsd(SsdAccessor* this, void* buf, uint32_t blk_id);

uint32_t GetSsdLength(SsdAccessor* this);

uint32_t GetSsdBlockNum(SsdAccessor* this);