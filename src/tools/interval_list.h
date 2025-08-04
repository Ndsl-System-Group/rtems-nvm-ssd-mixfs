#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "list.h"

typedef struct IntervalNode {
  uint32_t start;
  uint32_t length;
  ListNode list_node;
} IntervalNode;

typedef struct IntervalList {
  IntervalNode head_node;
  uint64_t total_nodes;
} IntervalList;

// ****************************** Public API ******************************

int InitIntervalList(IntervalList *interval_list);

void DestroyIntervalList(IntervalList *interval_list);

IntervalNode *AllocIntervalNode(IntervalList *interval_list, uint32_t start,
                                uint32_t length);

void DelIntervalNode(IntervalNode *interval_node);

IntervalNode *ListNodeToIntervalNode(ListNode *list_node);

IntervalNode *NextIntervalNode(IntervalNode *interval_node);

IntervalNode *PrevIntervalNode(IntervalNode *interval_node);

int AddAfterIntervalNode(IntervalList *interval_list,
                         IntervalNode *interval_node,
                         IntervalNode *new_interval_node);

int AddBeforeIntervalNode(IntervalList *interval_list,
                          IntervalNode *interval_node,
                          IntervalNode *new_interval_node);

void SetIntervalStart(IntervalList *interval_list, IntervalNode *interval_node,
                      uint32_t new_start);

void SetIntervalEnd(IntervalList *interval_list, IntervalNode *interval_node,
                    uint32_t new_end);

uint32_t GetIntervalLength(IntervalNode *interval_node);

uint32_t GetIntervalStart(IntervalNode *interval_node);

uint32_t GetIntervalEnd(IntervalNode *interval_node);

bool CheckIndexInInterval(IntervalNode *interval_node, uint32_t index);