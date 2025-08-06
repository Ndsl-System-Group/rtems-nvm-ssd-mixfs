#pragma once

typedef struct ListNode {
  struct ListNode *next;
  struct ListNode *prev;
} ListNode;

// ****************************** Public API ******************************

void ListInit(ListNode *head);

void ListAddAfter(ListNode *node, ListNode *new_node);

void ListAddBefore(ListNode *node, ListNode *new_node);

void ListDel(ListNode *node);

ListNode *Next(ListNode *node);

ListNode *Prev(ListNode *node);