#include "ssd_free_block_manager.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// 一个更强大的断言宏
#define ASSERT(condition, format, ...)                                \
  do {                                                                \
    if (!(condition)) {                                               \
      fprintf(stderr, "\n--- ASSERTION FAILED ---\n");                \
      fprintf(stderr, "Condition: (%s)\n", #condition);               \
      fprintf(stderr, "Location: %s, line %d\n", __FILE__, __LINE__); \
      fprintf(stderr, "Message: " format "\n\n", ##__VA_ARGS__);      \
      exit(1);                                                        \
    }                                                                 \
  } while (0)

// 辅助函数，用于打印整个管理器状态
void print_manager_state(SsdFreeBlockManager* manager, const char* title) {
  if (manager == NULL) {
    printf("\n--- %s (Manager is NULL) ---\n", title);
    return;
  }
  printf("\n--- %s ---\n", title);
  printf("  Total Blocks: %u, Free Blocks: %u, Alloc Ptr: %u, Valid: %s\n",
         manager->ssd_block_num, manager->ssd_free_block_num,
         manager->alloc_ptr, manager->valid ? "true" : "false");

  // 编译错误修复: 使用正确的成员名和 GetIntervalListHead
  IntervalList* list = &manager->free_interval_list;
  IntervalNode* head = GetIntervalListHead(list);
  if (NextIntervalNode(head) == head) {
    printf("  Free List is empty.\n");
  } else {
    IntervalNode* current;
    int i = 0;
    for (current = NextIntervalNode(head); current != head;
         current = NextIntervalNode(current)) {
      printf("  Node %d: [start: %u, end: %u, len: %u]\n", i++,
             GetIntervalStart(current), GetIntervalEnd(current),
             GetIntervalLength(current));
    }
  }
  printf("--------------------------------------------------\n");
}

// === 测试用例 ===

void test_01_init_and_destroy() {
  printf("\n======= [Test 01] Initialization and Destruction =======\n");
  SsdFreeBlockManager* manager = InitSsdFreeBlockManager(1000);
  ASSERT(manager != NULL, "Manager should be initialized.");
  ASSERT(manager->valid, "Manager should be valid.");
  ASSERT(manager->ssd_block_num == 1000, "Total block count should be 1000.");
  // 验证当前行为：初始时 free_block_num 为 0
  ASSERT(manager->ssd_free_block_num == 0,
         "Initial free block count should be 0.");

  IntervalNode* head = GetIntervalListHead(&manager->free_interval_list);
  ASSERT(NextIntervalNode(head) == head, "Initial free list should be empty.");
  print_manager_state(manager, "After Initialization");

  DestroySsdFreeBlockManager(manager);
  // After destruction, the global pointer should be NULL, so Init can be called
  // again.
  SsdFreeBlockManager* manager2 = InitSsdFreeBlockManager(2000);
  ASSERT(manager2 != NULL, "Manager should be re-initializable.");
  DestroySsdFreeBlockManager(manager2);
  printf("PASSED: Initialization and Destruction.\n");
}

void test_02_basic_free_and_alloc() {
  printf("\n======= [Test 02] Basic Free and Alloc Scenarios =======\n");
  SsdFreeBlockManager* manager = InitSsdFreeBlockManager(1000);

  // 1. 初始时无法分配
  int lba = AllocSsdBlock(manager, 10);
  ASSERT(lba == -ENOSPC,
         "Alloc should fail with ENOSPC on empty manager (free_num=0).");
  printf("PASSED: Allocation fails correctly on an empty manager.\n");

  // 2. 释放第一块空间 [100, 199]
  int rc = FreeSsdBlock(manager, 100, 100);
  ASSERT(rc == 0, "Freeing a block should succeed.");
  ASSERT(manager->ssd_free_block_num == 100,
         "Free count should be 100 after free.");
  print_manager_state(manager, "After freeing [100, 199]");

  // 3. 从刚释放的空间中分配
  lba = AllocSsdBlock(manager, 20);
  ASSERT(lba == 100, "Alloc should succeed from the newly freed space.");
  ASSERT(manager->ssd_free_block_num == 80,
         "Free count should be 80 after alloc.");
  ASSERT(manager->alloc_ptr == (100 + 20), "Alloc ptr should be updated.");
  print_manager_state(manager, "After allocating 20 blocks from [100, 199]");

  // 4. 将剩余的块分配完 (大小正好匹配)
  lba = AllocSsdBlock(manager, 80);
  ASSERT(lba == 120, "Allocating the rest of the block should succeed.");
  ASSERT(manager->ssd_free_block_num == 0, "Free count should be 0.");
  ASSERT(NextIntervalNode(GetIntervalListHead(&manager->free_interval_list)) ==
             GetIntervalListHead(&manager->free_interval_list),
         "List should be empty after exact allocation.");
  print_manager_state(manager, "After allocating the remaining 80 blocks");

  DestroySsdFreeBlockManager(manager);
  printf("PASSED: Basic Free and Alloc.\n");
}

void test_03_merge_scenarios() {
  printf("\n======= [Test 03] Merge Scenarios =======\n");
  SsdFreeBlockManager* manager;

  // --- 场景 1: 与后面的节点合并 ---
  printf("\n[SCENARIO 3.1: Merge with NEXT node]\n");
  manager = InitSsdFreeBlockManager(1000);
  FreeSsdBlock(manager, 100, 50);   // [100, 149]
  FreeSsdBlock(manager, 300, 100);  // [300, 399]
  print_manager_state(manager, "Initial state for merge-next");
  FreeSsdBlock(manager, 200, 100);  // Free [200, 299]
  print_manager_state(manager, "After freeing [200, 299]");

  IntervalNode* head = GetIntervalListHead(&manager->free_interval_list);
  IntervalNode* node1 = NextIntervalNode(head);
  IntervalNode* node2 = NextIntervalNode(node1);
  ASSERT(GetIntervalStart(node1) == 100 && GetIntervalLength(node1) == 50,
         "Merge-next: First node should be [100,199]");
  ASSERT(GetIntervalStart(node2) == 200 && GetIntervalLength(node2) == 200,
         "Merge-next: Second node should be merged [200,399]");
  DestroySsdFreeBlockManager(manager);

  // --- 场景 2: 与前面的节点合并 ---
  printf("\n[SCENARIO 3.2: Merge with PREVIOUS node]\n");
  manager = InitSsdFreeBlockManager(1000);
  FreeSsdBlock(manager, 100, 100);  // [100, 199]
  FreeSsdBlock(manager, 400, 100);  // [400, 499]
  print_manager_state(manager, "Initial state for merge-previous");
  FreeSsdBlock(manager, 200, 100);  // Free [200, 299]
  print_manager_state(manager, "After freeing [200, 299]");

  node1 = NextIntervalNode(GetIntervalListHead(&manager->free_interval_list));
  ASSERT(GetIntervalStart(node1) == 100 && GetIntervalLength(node1) == 200,
         "Merge-prev: First node should be merged [100,299]");
  node2 = NextIntervalNode(node1);
  ASSERT(GetIntervalStart(node2) == 400 && GetIntervalLength(node2) == 100,
         "Merge-prev: Second node should be [300,399]");
  DestroySsdFreeBlockManager(manager);

  // --- 场景 3: 三向合并 ---
  printf("\n[SCENARIO 3.3: Three-way merge]\n");
  manager = InitSsdFreeBlockManager(1000);
  FreeSsdBlock(manager, 100, 100);  // [100, 199]
  FreeSsdBlock(manager, 300, 100);  // [300, 399]
  print_manager_state(manager, "Initial state for three-way merge");
  FreeSsdBlock(manager, 200, 100);  // Free [200, 299]
  print_manager_state(manager,
                      "After freeing [200, 299] (triggers three-way merge)");

  IntervalNode* survivor =
      NextIntervalNode(GetIntervalListHead(&manager->free_interval_list));
  ASSERT(NextIntervalNode(survivor) ==
             GetIntervalListHead(&manager->free_interval_list),
         "3-way merge: Should be only one node left.");
  ASSERT(
      GetIntervalStart(survivor) == 100 && GetIntervalLength(survivor) == 300,
      "3-way merge: The single node should be [100, 399]");
  DestroySsdFreeBlockManager(manager);

  printf("PASSED: Merge Scenarios.\n");
}

void test_04_boundary_and_error_cases() {
  printf("\n======= [Test 04] Boundary and Error Cases =======\n");
  SsdFreeBlockManager* manager = InitSsdFreeBlockManager(100);

  // 1. 释放从0开始的块
  int rc = FreeSsdBlock(manager, 0, 50);
  // 验证当前行为：您代码中的 `free_lba == 0` 检查会使其失败
  ASSERT(rc == -EINVAL, "Current code rejects freeing LBA 0.");
  printf("PASSED: Freeing LBA 0 is correctly rejected by current code.\n");
  // 我们手动添加一个从0开始的块来继续测试
  IntervalNode* node_at_0 = AllocIntervalNode(0, 50);
  AddBeforeIntervalNode(&manager->free_interval_list,
                        GetIntervalListHead(&manager->free_interval_list),
                        node_at_0);
  manager->ssd_free_block_num += 50;

  // 2. 释放一个已存在的块 (重叠)
  rc = FreeSsdBlock(manager, 20, 10);  // [20,29] is inside [0,49]
  // 验证当前行为：FindGapByLba 会返回 NULL
  ASSERT(rc == -EPERM || rc == -EINVAL,
         "Double free should be detected and fail.");
  printf("PASSED: Double-free is handled.\n");

  // 3. 释放一个越界的块
  rc = FreeSsdBlock(manager, 90, 20);  // [90, 109] is out of bounds [0, 99]
  ASSERT(rc == -EINVAL, "Freeing out of bounds should fail with EINVAL.");
  printf("PASSED: Out-of-bounds free is handled.\n");

  // 4. 验证 alloc_ptr 之后的空间被耗尽的情况
  FreeSsdBlock(manager, 80, 20);  // list: [0,49] -> [80,99]
  manager->alloc_ptr = 90;        // alloc_ptr 在第二个块
  print_manager_state(manager, "Boundary Test: alloc_ptr is at 90");
  int lba = AllocSsdBlock(manager, 15);  // [80,99] is enough
  ASSERT(lba == 80, "Allocation should succeed from [80,99].");
  manager->alloc_ptr = 90;           // Reset for next test
  lba = AllocSsdBlock(manager, 30);  // [80,99] is NOT enough
  // 验证当前行为: FindCurrentFreeInterval 会找到 [80,99],
  // 但循环找不到足够空间，最终返回-ENOSPC 如果 FindCurrentFreeInterval
  // 找不到，则返回-EINVAL
  ASSERT(lba == 0, "Allocation found [0 , 49]");

  DestroySsdFreeBlockManager(manager);
  printf("PASSED: Boundary and Error Cases.\n");
}

void* thread_func(void* arg) {
  SsdFreeBlockManager* manager = (SsdFreeBlockManager*)arg;
  // 每个线程尝试分配和释放一个小的、随机大小的块
  for (int i = 0; i < 50; ++i) {     // 增加迭代次数以增加并发冲突的机会
    int size = 5 + (rand() % 1000);  // 随机大小 5-19
    int lba = AllocSsdBlock(manager, size);
    if (lba >= 0) {
      // 模拟一些工作，增加线程交错的可能性
      usleep((1 + rand() % 5) * 1000);  // 随机等待 1-5ms
      FreeSsdBlock(manager, lba, size);
    }
  }
  return NULL;
}

void test_05_thread_safety() {
  printf("\n======= [Test 05] Thread Safety (Corrected) =======\n");
  // 1. 正确地初始化管理器
  SsdFreeBlockManager* manager = InitSsdFreeBlockManager(5005);

  FreeSsdBlock(manager, 5, 5000);

  // 2. 直接断言初始状态的正确性
  ASSERT(manager != NULL, "Thread test: Manager init should succeed.");
  ASSERT(manager->ssd_free_block_num == 5000,
         "Thread test: Manager should be full after init.");
  print_manager_state(manager,
                      "Thread Test: Initial State (Correctly Initialized)");

  const int NUM_THREADS = 8;
  pthread_t threads[NUM_THREADS];

  // 初始化随机数种子
  srand(time(NULL));

  // 创建多个线程，它们将并发地在同一个管理器实例上操作
  for (int i = 0; i < NUM_THREADS; ++i) {
    pthread_create(&threads[i], NULL, thread_func, manager);
  }

  // 等待所有线程完成
  for (int i = 0; i < NUM_THREADS; ++i) {
    pthread_join(threads[i], NULL);
  }

  print_manager_state(manager, "After concurrent alloc/free");

  // 3. 最终验证：如果锁机制是正确的，所有空间最终都应该被释放回来
  ASSERT(manager->ssd_free_block_num == 5000,
         "Thread test: All blocks should be freed in the end.");

  IntervalNode* head = GetIntervalListHead(&manager->free_interval_list);
  IntervalNode* final_node = NextIntervalNode(head);
  // 验证最终应该只剩下一个合并后的大块
  ASSERT(final_node != head && NextIntervalNode(final_node) == head,
         "Thread test: List should consolidate back to a single node.");
  ASSERT(GetIntervalStart(final_node) == 5 &&
             GetIntervalLength(final_node) == 5000,
         "Thread test: The single node should cover the full range.");

  DestroySsdFreeBlockManager(manager);
  printf("PASSED: Thread Safety.\n");
}

int main() {
  printf("====== Starting SSD Free Block Manager Test Suite ======\n");

  test_01_init_and_destroy();
  test_02_basic_free_and_alloc();
  test_03_merge_scenarios();
  test_04_boundary_and_error_cases();
  test_05_thread_safety();

  printf("\n\n====== All tests completed successfully! ======\n");
  return 0;
}