#pragma once

#include <stdint.h>

// 正常格式化应提供 SSD 设备路径和 NVM 内存位置信息
// 这里直接假定解析后得到的信息（包括保留的 NVM 被映射后的地址）
// TODO(): 线性地址的类型
static const uintptr_t kNvmBasePtr = 0x10000000;  // 假设 NVM 地址为 256MB
static const uintptr_t kSsdBasePtr = 0x20000000;  // 假设 SSD 地址为 512MB
static const size_t kOneMegabyte = 1024 * 1024;
static const size_t kNvmLength = 256 * kOneMegabyte;
static const size_t kSsdLength = 512 * kOneMegabyte;

static const uint32_t kNvmBlockSize = 4 * 1024;
static const uint32_t kSsdBlockSize = 4 * 1024;