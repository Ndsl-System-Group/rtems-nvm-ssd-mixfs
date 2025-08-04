#include "interval_list.h"

#include <errno.h>
// #include <rtems.h>
#include <stddef.h>
#include <stdlib.h>

#ifndef RTEMS_CONTAINER_OF  // 使用 #ifndef 来避免重复定义
#define RTEMS_CONTAINER_OF(ptr, type, member) \
  ((type *)((char *)(ptr) - offsetof(type, member)))
#endif

// ****************************** Private API ******************************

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
  free(interval_list);
};

void MergeIntervalNode(IntervalList *interval_list,
                       IntervalNode *interval_node) {
  if (interval_node == NULL) {
    return;
  }

  uint32_t interval_node_start = GetIntervalStart(interval_node);
  uint32_t interval_node_end = GetIntervalEnd(interval_node);

  IntervalNode *prev_interval_node = PrevIntervalNode(interval_node);
  if (prev_interval_node != &interval_list->head_node &&
      GetIntervalEnd(prev_interval_node) + 1 == interval_node_start) {
    uint32_t new_start = GetIntervalStart(prev_interval_node);
    DelIntervalNode(prev_interval_node);
    SetIntervalStart(interval_list, interval_node, new_start);
    SetIntervalEnd(interval_list, interval_node, interval_node_end);
  }

  IntervalNode *next_interval_node = NextIntervalNode(interval_node);
  if (next_interval_node != &interval_list->head_node &&
      GetIntervalStart(next_interval_node) - 1 == interval_node_end) {
    uint32_t new_end = GetIntervalEnd(next_interval_node);
    DelIntervalNode(next_interval_node);
    SetIntervalEnd(interval_list, interval_node, new_end);
    SetIntervalStart(interval_list, interval_node, interval_node_start);
  }
}

// ****************************** Public API ******************************

IntervalNode *AllocIntervalNode(IntervalList *interval_list, uint32_t start,
                                uint32_t length) {
  if (interval_list == NULL) {
    return NULL;
  }

  IntervalNode *interval_node = malloc(sizeof(IntervalNode));
  interval_node->start = start;
  interval_node->length = length;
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

void SetIntervalStart(IntervalList *interval_list, IntervalNode *interval_node,
                      uint32_t new_start) {
  if (interval_node == NULL) {
    return;
  }
  interval_node->start = new_start;
  MergeIntervalNode(interval_list, interval_node);
};

void SetIntervalEnd(IntervalList *interval_list, IntervalNode *interval_node,
                    uint32_t new_end) {
  if (interval_node == NULL) {
    return;
  }

  uint32_t end = GetIntervalEnd(interval_node);
  int end_distance = new_end - end;
  uint32_t new_length = GetIntervalLength(interval_node) + end_distance;
  SetIntervalLength(interval_node, new_length);
  MergeIntervalNode(interval_list, interval_node);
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