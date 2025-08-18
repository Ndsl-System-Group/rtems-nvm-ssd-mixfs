#include "list.h"

#include <stddef.h>

// ****************************** Public API ******************************

/**
 * 由使用者完成内存申请工作
 * 与 bitmap 申请内存的情况不太一样
 * bitmap 需要一段连续的不定长的空间，List 允许离散
 */
void ListInit(ListNode *head) {
  head->next = head;
  head->prev = head;
}

void ListAddAfter(ListNode *node, ListNode *new_node) {
  new_node->next = node->next;
  new_node->prev = node;
  node->next->prev = new_node;
  node->next = new_node;
};

void ListAddBefore(ListNode *node, ListNode *new_node) {
  new_node->next = node;
  new_node->prev = node->prev;
  node->prev->next = new_node;
  node->prev = new_node;
};

void ListDel(ListNode *node) {
  if (node == NULL) {
    return;
  }
  node->prev->next = node->next;
  node->next->prev = node->prev;
  node->prev = node;
  node->next = node;
};

ListNode *Next(ListNode *node) {
  if (node == NULL) {
    return NULL;
  }
  return node->next;
}

ListNode *Prev(ListNode *node) {
  if (node == NULL) {
    return NULL;
  }
  return node->prev;
}