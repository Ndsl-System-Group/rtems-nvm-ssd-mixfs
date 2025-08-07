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
    }                                                                       \
  } while (0)

// 辅助函数，用于打印整个链表
void print_list(IntervalList *list, const char *title) {
  printf("\n--- %s ---\n", title);
  IntervalNode *head = &list->head_node;
  if (NextIntervalNode(head) == head) {
    printf("  List is empty.\n");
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
  IntervalList list;  // 在栈上创建
  int status = InitIntervalList(&list);
  ASSERT(status == 0, "List should be initialized successfully.");
  ASSERT(NextIntervalNode(&list.head_node) == &list.head_node,
         "A new list should be empty.");
  print_list(&list, "Initial Empty List");

  // 添加一个节点再销毁，以测试 DestroyIntervalList 是否正确释放内部节点
  AddAfterIntervalNode(&list, &list.head_node, AllocIntervalNode(10, 5));
  DestroyIntervalList(&list);  // 销毁内部节点，但不释放 list 本身
  printf("PASSED: List initialization and destruction.\n");
}

void test_add_and_merge_scenarios() {
  printf("\n======= Test: Add and Auto-Merge Scenarios =======\n");
  IntervalList list;
  IntervalNode *head;

  // --- 场景 1: 无合并 ---
  printf("\n[SCENARIO 1: Adding non-adjacent nodes]\n");
  InitIntervalList(&list);
  head = &list.head_node;
  IntervalNode *n10 = AllocIntervalNode(10, 10);  // [10, 19]
  IntervalNode *n30 = AllocIntervalNode(30, 10);  // [30, 39]
  AddAfterIntervalNode(&list, head, n30);
  AddAfterIntervalNode(&list, head, n10);
  print_list(&list, "After adding [10,19] and [30,39]");
  ASSERT(NextIntervalNode(head) == n10, "Scenario 1: First node should be n10");
  ASSERT(NextIntervalNode(n10) == n30, "Scenario 1: Second node should be n30");
  DestroyIntervalList(&list);

  // --- 场景 2: 与后一个节点合并 ---
  printf("\n[SCENARIO 2: Merge with the NEXT node]\n");
  InitIntervalList(&list);
  head = &list.head_node;
  IntervalNode *s2_n10 = AllocIntervalNode(10, 10);  // [10, 19]
  IntervalNode *s2_n20 = AllocIntervalNode(20, 10);  // [20, 29]
  AddAfterIntervalNode(&list, head, s2_n10);
  AddAfterIntervalNode(&list, s2_n10, s2_n20);  // Add [20,29] after [10,19]
  print_list(&list, "After adding [20,29]");
  // s2_n20 是幸存者
  ASSERT(NextIntervalNode(head) == s2_n20,
         "Scenario 2: Survivor should be the first node");
  ASSERT(GetIntervalStart(s2_n20) == 10,
         "Scenario 2: Survivor start should be 10");
  ASSERT(GetIntervalEnd(s2_n20) == 29, "Scenario 2: Survivor end should be 29");
  ASSERT(NextIntervalNode(s2_n20) == head,
         "Scenario 2: List should have only one node");
  DestroyIntervalList(&list);

  // --- 场景 3: 与前一个节点合并 ---
  printf("\n[SCENARIO 3: Merge with the PREVIOUS node]\n");
  InitIntervalList(&list);
  head = &list.head_node;
  IntervalNode *s3_n20 = AllocIntervalNode(20, 10);  // [20, 29]
  IntervalNode *s3_n10 = AllocIntervalNode(10, 10);  // [10, 19]
  AddAfterIntervalNode(&list, head, s3_n20);
  AddBeforeIntervalNode(&list, s3_n20, s3_n10);  // Add [10,19] before [20,29]
  print_list(&list, "After adding [10,19]");
  // s3_n10 是幸存者
  ASSERT(NextIntervalNode(head) == s3_n10,
         "Scenario 3: Survivor should be the first node");
  ASSERT(GetIntervalStart(s3_n10) == 10,
         "Scenario 3: Survivor start should be 10");
  ASSERT(GetIntervalEnd(s3_n10) == 29, "Scenario 3: Survivor end should be 29");
  ASSERT(NextIntervalNode(s3_n10) == head,
         "Scenario 3: List should have only one node");
  DestroyIntervalList(&list);

  // --- 场景 4: 三向合并 ---
  printf("\n[SCENARIO 4: Three-way merge]\n");
  InitIntervalList(&list);
  head = &list.head_node;
  IntervalNode *s4_n10 = AllocIntervalNode(10, 5);   // [10, 14]
  IntervalNode *s4_n30 = AllocIntervalNode(20, 10);  // [20, 29]
  AddAfterIntervalNode(&list, head, s4_n30);
  AddAfterIntervalNode(&list, head, s4_n10);
  print_list(&list, "Initial state for three-way merge");

  IntervalNode *s4_n15 = AllocIntervalNode(15, 5);  // [15, 19]
  AddAfterIntervalNode(&list, s4_n10, s4_n15);      // 插入中间节点
  print_list(&list, "After adding [15,19]");
  // s4_n15 是幸存者
  IntervalNode *survivor = NextIntervalNode(head);
  ASSERT(survivor == s4_n15,
         "Scenario 4: The inserted node should be the survivor");
  ASSERT(GetIntervalStart(survivor) == 10,
         "Scenario 4: Final start should be 10");
  ASSERT(GetIntervalEnd(survivor) == 29, "Scenario 4: Final end should be 29");
  ASSERT(NextIntervalNode(survivor) == head,
         "Scenario 4: Should be only one node");
  DestroyIntervalList(&list);

  printf("PASSED: Add and auto-merge scenarios.\n");
}

void test_set_operations_are_isolated() {
  printf("\n======= Test: Set operations DO NOT trigger merge =======\n");
  IntervalList list;
  InitIntervalList(&list);
  IntervalNode *head = &list.head_node;

  IntervalNode *n10 = AllocIntervalNode(10, 5);  // [10, 14]
  IntervalNode *n20 = AllocIntervalNode(20, 5);  // [20, 24]
  AddAfterIntervalNode(&list, head, n20);
  AddAfterIntervalNode(&list, head, n10);
  print_list(&list, "Initial state for Set isolation test");

  // --- 验证 SetEnd 不会触发合并 ---
  printf("\n[SCENARIO: SetEnd creates an adjacent situation]\n");
  SetIntervalEnd(n10, 19);  // 把 [10,14] 变成 [10,19].
  print_list(&list, "After SetIntervalEnd(n10, 19)");

  // 断言列表仍然有两个节点，证明没有发生合并
  ASSERT(NextIntervalNode(head) == n10,
         "SetEnd isolation: n10 should still be the first node.");
  ASSERT(NextIntervalNode(n10) == n20,
         "SetEnd isolation: n20 should still be the second node.");
  ASSERT(GetIntervalEnd(n10) == 19, "SetEnd isolation: End of n10 is updated.");
  printf("PASSED: Set operations do not cause merges.\n");

  DestroyIntervalList(&list);
}

void test_edge_cases() {
  printf("\n======= Test: Edge Case Scenarios =======\n");
  IntervalList list;
  InitIntervalList(&list);
  IntervalNode *head = &list.head_node;

  // --- 场景: 在链表头部插入并合并 ---
  printf("\n[SCENARIO: Add at head and merge]\n");
  IntervalNode *n20 = AllocIntervalNode(20, 10);
  AddAfterIntervalNode(&list, head, n20);  // List: [20,29]

  IntervalNode *n10 = AllocIntervalNode(10, 10);
  AddBeforeIntervalNode(&list, n20, n10);  // 在 n20 前插入 n10，触发合并

  print_list(&list, "After adding [10,19] at the head");
  IntervalNode *survivor = NextIntervalNode(head);
  ASSERT(GetIntervalStart(survivor) == 10, "Add at head: start should be 10");
  ASSERT(GetIntervalEnd(survivor) == 29, "Add at head: end should be 29");
  ASSERT(NextIntervalNode(survivor) == head,
         "Add at head: should be only one node");

  // --- 场景: 向空链表添加 ---
  DestroyIntervalList(&list);
  InitIntervalList(&list);  // 重新初始化
  printf("\n[SCENARIO: Add to empty list]\n");
  IntervalNode *first_node = AllocIntervalNode(100, 50);
  AddAfterIntervalNode(&list, head, first_node);
  print_list(&list, "After adding the first node");
  ASSERT(NextIntervalNode(head) == first_node, "First node should be added");
  ASSERT(GetIntervalStart(first_node) == 100,
         "First node should have correct value");

  DestroyIntervalList(&list);
  printf("PASSED: Edge cases handled correctly.\n");
}

int main() {
  printf("====== Starting Interval List Test Suite ======\n");

  test_initialization_and_destruction();
  test_add_and_merge_scenarios();
  test_set_operations_are_isolated();
  test_edge_cases();

  printf("\n\n====== All tests completed successfully! ======\n");
  return 0;
}