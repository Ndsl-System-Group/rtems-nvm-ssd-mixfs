#include "interval_list.h"

#include <errno.h>
// #include <rtems.h>
#include <stddef.h>
#include <stdlib.h>

#ifndef RTEMS_CONTAINER_OF  // 使用 #ifndef 来避免重复定义
#define RTEMS_CONTAINER_OF(ptr, type, member) \
  ((type *)((char *)(ptr) - offsetof(type, member)))
#endif

/**
 * 区间链表当前实现的缺陷：
 * 1) set 不会进行自动合并。
 *    对于 SSD 空闲块管理来说可以接受：因为只有在申请块的时候，
 *    才会使用 set 将区间缩小，不会触发区间合并，
 *    且在缩小区间时，需严格按照设置 start 再 end 的顺序。
 */

// ****************************** Private API ******************************

void MergeIntervalNode(IntervalList *interval_list,
                       IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return;
  }

  uint32_t interval_node_start = GetIntervalStart(interval_node);
  uint32_t interval_node_end = GetIntervalEnd(interval_node);
  uint32_t new_start = interval_node_start;
  uint32_t new_end = interval_node_end;

  IntervalNode *prev_interval_node = PrevIntervalNode(interval_node);
  if (prev_interval_node != &interval_list->head_node &&
      GetIntervalEnd(prev_interval_node) + 1 == interval_node_start) {
    new_start = GetIntervalStart(prev_interval_node);
    DelIntervalNode(prev_interval_node);
  }

  IntervalNode *next_interval_node = NextIntervalNode(interval_node);
  if (next_interval_node != &interval_list->head_node &&
      GetIntervalStart(next_interval_node) - 1 == interval_node_end) {
    new_end = GetIntervalEnd(next_interval_node);
    DelIntervalNode(next_interval_node);
  }

  SetIntervalStart(interval_node, new_start);
  SetIntervalEnd(interval_node, new_end);
}

// ****************************** Public API ******************************

int InitIntervalList(IntervalList *interval_list) {
  if (interval_list == NULL) {
    return -EINVAL;
  }

  ListInit(&interval_list->head_node.list_node);
  interval_list->head_node.start = 0;
  interval_list->head_node.length = 1;

  interval_list->total_nodes = 0;
  return 0;
};

void DestroyIntervalList(IntervalList *interval_list) {
  if (interval_list == NULL) {
    return;
  }

  IntervalNode *current_interval_node =
      NextIntervalNode(&interval_list->head_node);
  while (current_interval_node != &interval_list->head_node) {
    IntervalNode *next_interval_node = NextIntervalNode(current_interval_node);
    DelIntervalNode(current_interval_node);
    current_interval_node = next_interval_node;
  }
};

IntervalNode *GetIntervalListHead(IntervalList *interval_list) {
  return &interval_list->head_node;
}

IntervalNode *AllocIntervalNode(uint32_t start, uint32_t length) {
  IntervalNode *interval_node = malloc(sizeof(IntervalNode));
  if (interval_node == NULL) {
    return NULL;
  }
  interval_node->start = start;
  interval_node->length = length;
  ListInit(&interval_node->list_node);
  return interval_node;
};

void DelIntervalNode(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return;
  }

  ListDel(&interval_node->list_node);
  free(interval_node);
};

IntervalNode *ListNodeToIntervalNode(ListNode *list_node) {
  if (list_node == NULL) {
    return NULL;
  }

  IntervalNode *interval_node =
      RTEMS_CONTAINER_OF(list_node, IntervalNode, list_node);
  return interval_node;
}

IntervalNode *NextIntervalNode(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return NULL;
  }
  return ListNodeToIntervalNode(Next(&interval_node->list_node));
};

IntervalNode *PrevIntervalNode(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return NULL;
  }
  return ListNodeToIntervalNode(Prev(&interval_node->list_node));
};

int AddAfterIntervalNode(IntervalList *interval_list,
                         IntervalNode *interval_node,
                         IntervalNode *new_interval_node) {
  if (interval_node == NULL || new_interval_node == NULL) {
    return -EINVAL;
  }
  ListAddAfter(&interval_node->list_node, &new_interval_node->list_node);
  MergeIntervalNode(interval_list, new_interval_node);
  return 0;
};

int AddBeforeIntervalNode(IntervalList *interval_list,
                          IntervalNode *interval_node,
                          IntervalNode *new_interval_node) {
  if (interval_node == NULL || new_interval_node == NULL) {
    return -EINVAL;
  }
  ListAddBefore(&interval_node->list_node, &new_interval_node->list_node);
  MergeIntervalNode(interval_list, new_interval_node);
  return 0;
};

void SetIntervalLength(IntervalNode *interval_node, uint32_t new_length) {
  if (interval_node == NULL) {
    return;
  }
  interval_node->length = new_length;
}

void SetIntervalStart(IntervalNode *interval_node, uint32_t new_start) {
  if (interval_node == NULL) {
    return;
  }
  interval_node->start = new_start;
};

void SetIntervalEnd(IntervalNode *interval_node, uint32_t new_end) {
  if (interval_node == NULL) {
    return;
  }

  uint32_t start = GetIntervalStart(interval_node);
  uint32_t new_length = new_end - start + 1;
  if (new_end < start) {
    new_length = 0;
  }

  SetIntervalLength(interval_node, new_length);
};

uint32_t GetIntervalLength(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return 0;
  }
  return interval_node->length;
};

uint32_t GetIntervalStart(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return 0;
  }
  return interval_node->start;
};

uint32_t GetIntervalEnd(IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return 0;
  }
  return GetIntervalStart(interval_node) + GetIntervalLength(interval_node) - 1;
};

bool CheckIndexInInterval(IntervalNode *interval_node, uint32_t index) {
  return (GetIntervalStart(interval_node) <= index &&
          index <= GetIntervalEnd(interval_node));
}