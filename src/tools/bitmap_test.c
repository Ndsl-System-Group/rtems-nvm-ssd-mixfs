#include "bitmap.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

// 宏定义，用于简化测试断言
#define ASSERT(condition, message)                                          \
  do {                                                                      \
    if (!(condition)) {                                                     \
      fprintf(stderr, "Assertion failed: (%s) at %s:%d - %s\n", #condition, \
              __FILE__, __LINE__, message);                                 \
      exit(1);                                                              \
    }                                                                       \
  } while (0)

void test_creation_and_destruction() {
  printf("--- Test: Creation and Destruction ---\n");
  const uint64_t size = 1024;
  BitMap *bm = AllocBitMap(size);
  ASSERT(bm != NULL, "AllocBitMap should not return NULL for valid size.");
  ASSERT(bm->size == size, "Bitmap size is incorrect after initialization.");
  ASSERT(bm->word != NULL, "Bitmap word array should be allocated.");
  printf("AllocBitMap PASSED.\n");

  DestroyBitMap(bm);
  printf("DestroyBitMap PASSED.\n");
  printf("--- Test PASSED ---\n\n");
}

void test_set_clear_test_logic() {
  printf("--- Test: Set, Clear, and Test Logic ---\n");
  const uint64_t size = 100;
  BitMap *bm = AllocBitMap(size);
  ASSERT(bm != NULL, "AllocBitMap failed.");

  printf("Testing bit 42...\n");
  ASSERT(GetBit(bm, 42) == 0, "A new bit should initially be 0.");
  printf("Initial state (0) PASSED.\n");

  ASSERT(SetBit(bm, 42) == 0, "SetBit should return 0 on success.");
  ASSERT(GetBit(bm, 42) == 1, "Bit should be 1 after SetBit.");
  printf("SetBit and GetBit (1) PASSED.\n");

  ASSERT(ClearBit(bm, 42) == 0, "ClearBit should return 0 on success.");
  ASSERT(GetBit(bm, 42) == 0, "Bit should be 0 after ClearBit.");
  printf("ClearBit and GetBit (0) PASSED.\n");

  DestroyBitMap(bm);
  printf("--- Test PASSED ---\n\n");
}

void test_boundary_conditions() {
  printf("--- Test: Boundary Conditions ---\n");
  const uint64_t size = 128;
  BitMap *bm = AllocBitMap(size);
  ASSERT(bm != NULL, "AllocBitMap failed.");

  // 测试第一个位 (bit 0)
  SetBit(bm, 0);
  ASSERT(GetBit(bm, 0) == 1, "Failed to set the first bit (0).");
  ClearBit(bm, 0);
  ASSERT(GetBit(bm, 0) == 0, "Failed to clear the first bit (0).");
  printf("First bit (0) test PASSED.\n");

  // 测试最后一个位 (bit size-1)
  SetBit(bm, size - 1);
  ASSERT(GetBit(bm, size - 1) == 1, "Failed to set the last bit.");
  ClearBit(bm, size - 1);
  ASSERT(GetBit(bm, size - 1) == 0, "Failed to clear the last bit.");
  printf("Last bit (%llu) test PASSED.\n", size - 1);

  // 测试跨字边界 (word boundary), e.g., 31 and 32 for uint32_t
  uint8_t bits_per_word = bm->bits_per_word;
  SetBit(bm, bits_per_word - 1);
  SetBit(bm, bits_per_word);
  ASSERT(GetBit(bm, bits_per_word - 1) == 1,
         "Failed at word boundary (lower).");
  ASSERT(GetBit(bm, bits_per_word) == 1, "Failed at word boundary (upper).");
  printf("Word boundary test (%u and %u) PASSED.\n", bits_per_word - 1,
         bits_per_word);

  DestroyBitMap(bm);
  printf("--- Test PASSED ---\n\n");
}

void test_invalid_inputs() {
  printf("--- Test: Invalid Inputs ---\n");
  const uint64_t size = 100;
  BitMap *bm = AllocBitMap(size);
  ASSERT(bm != NULL, "AllocBitMap failed.");

  // 测试越界
  ASSERT(SetBit(bm, size) == -EINVAL,
         "SetBit should fail for out-of-bounds index.");
  ASSERT(SetBit(bm, size + 10) == -EINVAL,
         "SetBit should fail for out-of-bounds index.");
  ASSERT(ClearBit(bm, size) == -EINVAL,
         "ClearBit should fail for out-of-bounds index.");
  printf("Out-of-bounds checks PASSED.\n");

  // 测试对 NULL 指针的操作
  DestroyBitMap(NULL);  // 应该能安全处理
  ASSERT(SetBit(NULL, 0) == -EINVAL, "SetBit(NULL) should fail.");
  ASSERT(ClearBit(NULL, 10) == -EINVAL, "ClearBit(NULL) should fail.");
  ASSERT(GetBit(NULL, 20) == -EINVAL, "GetBit(NULL) should return 0.");
  printf("NULL pointer checks PASSED.\n");

  DestroyBitMap(bm);
  printf("--- Test PASSED ---\n\n");
}

int main() {
  printf("====== Starting BitMap Test Suite ======\n\n");

  test_creation_and_destruction();
  test_set_clear_test_logic();
  test_boundary_conditions();
  test_invalid_inputs();

  printf("====== All BitMap tests completed successfully! ======\n");

  return 0;
}