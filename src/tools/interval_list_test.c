#include "interval_list.h"  // 包含你的头文件

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

// 一个简单的断言宏
#define ASSERT(condition, message)                                          \
  do {                                                                      \
    if (!(condition)) {                                                     \
      fprintf(stderr, "Assertion failed: (%s) at %s:%d - %s\n", #condition, \
              __FILE__, __LINE__, message);                                 \
      exit(1);                                                              \
    } else {                                                                \
      printf("PASSED: %s\n", message);                                      \
    }                                                                       \
  } while (0)

// 辅助函数，用于打印整个链表
void print_list(IntervalList *list, const char *title) {
  printf("\n--- %s ---\n", title);
  IntervalNode *head = &list->head_node;
  if (NextIntervalNode(head) == head) {
    printf("List is empty.\n");
    return;
  }
  IntervalNode *current;
  int i = 0;
  for (current = NextIntervalNode(head); current != head;
       current = NextIntervalNode(current)) {
    printf("  Node %d: [start: %u, end: %u, len: %u]\n", i++,
           GetIntervalStart(current), GetIntervalEnd(current),
           GetIntervalLength(current));
  }
  printf("-------------------\n");
}

void test_initialization_and_destruction() {
  printf("\n======= Test: Initialization and Destruction =======\n");
  IntervalList *list = InitIntervalList();
  ASSERT(list != NULL, "List Manager should be initialized.");
  ASSERT(NextIntervalNode(&list->head_node) == &list->head_node,
         "A new list should be empty.");
  print_list(list, "Initial Empty List");

  DestroyIntervalList(list);
  printf("PASSED: List Manager destruction.\n");
}

// test_main.c

void test_add_and_merge_scenarios() {
  printf("\n======= Test: Add and Auto-Merge Scenarios =======\n");
  IntervalList *list = InitIntervalList();
  IntervalNode *head = &list->head_node;

  // --- 场景 1: 无合并 (不变) ---
  printf("\n[SCENARIO 1: Adding non-adjacent nodes]\n");
  IntervalNode *n10 = AllocIntervalNode(list, 10, 10);
  IntervalNode *n30 = AllocIntervalNode(list, 30, 10);
  AddAfterIntervalNode(list, head, n10);
  AddAfterIntervalNode(list, n10, n30);
  print_list(list, "After adding [10,19] and [30,39]");
  ASSERT(NextIntervalNode(n10) == n30, "Nodes should be [10]->[30]");

  // --- 场景 2: 修正后的测试 ---
  printf("\n[SCENARIO 2: Add and merge with the next node]\n");
  IntervalNode *n20_to_insert = AllocIntervalNode(list, 20, 10);  // [20, 29]
  AddAfterIntervalNode(list, n10, n20_to_insert);  // 插入n20, 它应与n30合并
  print_list(list, "After adding [20,29]");

  // **正确的断言方式：检查幸存者节点的状态**
  // 此时 n10 应该是幸存者，n20和n30被删除
  ASSERT(GetIntervalStart(n20_to_insert) == 10,
         "Merge with next:幸存者n10的start应为10");
  ASSERT(GetIntervalEnd(n20_to_insert) == 39,
         "Merge with next:幸存者n10的end应为39");
  ASSERT(GetIntervalLength(n20_to_insert) == 30,
         "Merge with next:幸存者n10的len应为30");
  ASSERT(NextIntervalNode(n20_to_insert) == head,
         "Merge with next:链表应在n10后结束");

  // --- 场景 3: 修正后的测试 ---
  printf("\n[SCENARIO 3: Add and trigger a three-way merge]\n");
  // 重置链表以进行干净的测试
  DestroyIntervalList(list);
  list = InitIntervalList();
  head = &list->head_node;

  IntervalNode *m10 = AllocIntervalNode(list, 10, 5);   // [10, 14]
  IntervalNode *m20 = AllocIntervalNode(list, 20, 10);  // [20, 29]
  AddAfterIntervalNode(list, head, m10);
  AddAfterIntervalNode(list, m10, m20);

  IntervalNode *m15_to_insert = AllocIntervalNode(list, 15, 5);  // [15, 19]
  AddAfterIntervalNode(list, m10, m15_to_insert);  // 插入m15，触发三向合并

  print_list(list, "After adding [15,19] for three-way merge");

  // **正确的断言方式：检查链表的最终状态**
  IntervalNode *survivor = NextIntervalNode(head);
  ASSERT(survivor != head, "Three-way merge: List should not be empty");
  ASSERT(GetIntervalStart(survivor) == 10,
         "Three-way merge: Final start should be 10");
  ASSERT(GetIntervalEnd(survivor) == 29,
         "Three-way merge: Final end should be 29");
  ASSERT(GetIntervalLength(survivor) == 20,
         "Three-way merge: Final length should be 20");
  ASSERT(NextIntervalNode(survivor) == head,
         "Three-way merge: Should be only one node in the list");

  DestroyIntervalList(list);
}

void test_set_triggers_merge() {
  printf("\n======= Test: Set operations triggering merge =======\n");
  IntervalList *list = InitIntervalList();
  IntervalNode *head = &list->head_node;

  IntervalNode *n10 = AllocIntervalNode(list, 10, 5);  // [10, 14]
  IntervalNode *n20 = AllocIntervalNode(list, 20, 5);  // [20, 24]
  AddAfterIntervalNode(list, head, n10);
  AddAfterIntervalNode(list, n10, n20);
  print_list(list, "Initial state for Set trigger test");

  // --- 通过 SetIntervalStart 触发合并 ---
  printf("\n[SCENARIO: SetStart triggers merge]\n");
  SetIntervalStart(list, n20, 15);  // 把 [20,24] 变成 [15,19]. 它会吃掉 [10,14]
  print_list(list, "After SetIntervalStart(n20, 15)");
  ASSERT(GetIntervalStart(n20) == 10, "SetStart merge: start should be 10");
  ASSERT(GetIntervalEnd(n20) == 19, "SetStart merge: end should be 19");
  ASSERT(NextIntervalNode(head) == n20,
         "SetStart merge: n20 should be the only node");
  ASSERT(NextIntervalNode(n20) == head,
         "SetStart merge: list should end after n20");

  DestroyIntervalList(list);
}

void test_edge_cases() {
  printf("\n======= Test: Edge Case Scenarios =======\n");
  IntervalList *list = InitIntervalList();
  IntervalNode *head = &list->head_node;

  // --- 场景: 在链表头部插入并合并 ---
  printf("\n[SCENARIO: Add at head and merge]\n");
  IntervalNode *n20 = AllocIntervalNode(list, 20, 10);
  AddAfterIntervalNode(list, head, n20);  // List: [20,29]

  IntervalNode *n10 = AllocIntervalNode(list, 10, 10);
  AddBeforeIntervalNode(list, n20, n10);  // 插入n10, 它应该吃掉n20

  print_list(list, "After adding [10,19] at the head");
  IntervalNode *survivor = NextIntervalNode(head);
  ASSERT(GetIntervalStart(survivor) == 10, "Add at head: start should be 10");
  ASSERT(GetIntervalEnd(survivor) == 29, "Add at head: end should be 29");
  ASSERT(NextIntervalNode(survivor) == head,
         "Add at head: should be only one node");

  // --- 场景: 向空链表添加 ---
  DestroyIntervalList(list);
  list = InitIntervalList();
  head = &list->head_node;
  printf("\n[SCENARIO: Add to empty list]\n");
  IntervalNode *first_node = AllocIntervalNode(list, 100, 50);
  AddAfterIntervalNode(list, head, first_node);
  print_list(list, "After adding the first node");
  ASSERT(NextIntervalNode(head) == first_node, "First node should be added");
  ASSERT(GetIntervalStart(first_node) == 100,
         "First node should have correct value");

  DestroyIntervalList(list);
}

int main() {
  printf("====== Starting Interval List Test Suite ======\n");

  test_initialization_and_destruction();
  test_add_and_merge_scenarios();
  test_set_triggers_merge();
  test_edge_cases();

  printf("\n====== All tests completed successfully! ======\n");
  return 0;
}