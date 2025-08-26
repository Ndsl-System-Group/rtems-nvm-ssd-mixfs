#ifndef DIR_EXTRA_HASHTABLE_H
#define DIR_EXTRA_HASHTABLE_H

#include "hashtable.h"

// 当 dinode 存不下的时候，重新申请一个hashtable（ht），挂载在一个链表上面
typedef struct ht_chain_node_t
{
  struct ht_chain_node_t* next; // 8.26 联调
  
  HashTable_t extra_hashtable;

} ht_chain_node_t;

mixfs_ino hashtable_chain_node_find_ino(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    uint32_t         in_doff, 
    uint32_t*        out_doff 
);

// 在hash表节点里面插入一个目录项
int hashtable_chain_node_insert_entry(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    size_t           namelen, 
    mixfs_ino        ino, 
    uint16_t         file_type 
);

ht_chain_node_t* hashtable_chain_create_ht();
void hashtable_chain_free(ht_chain_node_t** head);

mixfs_ino hashtable_chain_find_ino(
    ht_chain_node_t* head, 
    const char*      name, 
    uint32_t*        entry_off 
);

int hashtable_chain_insert_entry(
    ht_chain_node_t** head, 
    const char*       name, 
    size_t            namelen, 
    mixfs_ino         ino, 
    uint16_t          file_type 
);

int hashtable_chain_del_key(ht_chain_node_t** head, const char *name);

int hashtable_chain_del_by_off(ht_chain_node_t** head, uint32_t entry_off);

int hashtable_chain_update(
    ht_chain_node_t* head, 
    const char*      name, 
    mixfs_ino        new_ino, 
    uint16_t         file_type 
);

ht_chain_node_t* 
hashtable_chain_get_ht_node(ht_chain_node_t* head, uint32_t *entry_off);

#endif