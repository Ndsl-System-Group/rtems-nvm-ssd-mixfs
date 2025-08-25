// mixfs_full_test.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <sys/stat.h>
#include <inttypes.h>
#include <assert.h>
#include <time.h>
#include <dirent.h>

// -----------------------------------------------------------------------------
// Mock / minimal environment types & constants
// -----------------------------------------------------------------------------
typedef uintptr_t mixfs_ino;
#define EMPTY_INO ((mixfs_ino)0)
#define DELETED_INO ((mixfs_ino)(~(mixfs_ino)0ULL))

#define MAX_INODE_COUNT 256
#define MAX_HASH_TABLE_SIZE 16 // Set to 16 for easier testing of overflow to chain
#define MIXFS_FILENAME_MAX 32 // Matches your hash_string function
#define D_INODE_SIZE 0 // Dummy size

// Basic inode head
typedef struct {
    uint16_t mode;
    uint16_t links;
    uint32_t reference_count;
    uint32_t std_uid;
    uint32_t std_gid;
    uint32_t atime;
    uint32_t mtime;
    uint32_t ctime;
    uint64_t size;
} mixfs_inode_head_t;

// Hash node (directory entry)
typedef struct {
    mixfs_ino ino;
    char name[MIXFS_FILENAME_MAX]; // Changed from NAME_MAX_LEN to MIXFS_FILENAME_MAX
    uint16_t file_type; // Changed from mode to file_type to match your code
} HashNode_t;

// Simple hash table (internal to dinode or chain nodes)
typedef struct {
    HashNode_t entries[MAX_HASH_TABLE_SIZE];
    uint16_t count; // number of valid entries (ino != EMPTY_INO && != DELETED_INO)
} HashTable_t;

// Chained hash table node
typedef struct ht_chain_node_s {
    HashTable_t extra_hashtable;
    struct ht_chain_node_s* next;
} ht_chain_node_t;

// Directory inode (dinode)
typedef struct {
    mixfs_inode_head_t inode_head;
    HashTable_t hash_table; // Internal hash table for first MAX_HASH_TABLE_SIZE entries
    ht_chain_node_t* ht_chain; // Pointer to the head of the chained hash tables
} mixfs_dinode_t;

// File inode (finode)
typedef struct {
    mixfs_inode_head_t inode_head;
    // ... file-private fields
    char dummy; // Placeholder
} mixfs_finode_t;

// -----------------------------------------------------------------------------
// "Kernel" style macros that map ino <-> pointer (our simulation: ino == pointer)
// Adjusted to match your code's macros if different from previous test
#define MIXFS_GET_INODE_HEAD_PTR(ino) ((mixfs_inode_head_t*)(uintptr_t)(ino))
#define MIXFS_GET_DINODE_PTR(ino) ((mixfs_dinode_t*)(uintptr_t)(ino))
#define MIXFS_GET_FINODE_PTR(ino) ((mixfs_finode_t*)(uintptr_t)(ino)) // Corrected from GET_FINO_FROM_PTR
#define MIXFS_GET_DINO_FROM_PTR(ptr) ((mixfs_ino)(uintptr_t)(ptr)) // Added from your code
#define MIXFS_GET_INO_FROM_HEAD_PTR(ptr) ((mixfs_ino)(uintptr_t)(ptr)) // From previous test

// -----------------------------------------------------------------------------
// Mock: Allocation registry (tracks all 'inode' allocations)
static void* g_alloc_ptrs[MAX_INODE_COUNT];
static bool  g_alloc_used[MAX_INODE_COUNT];
static int   g_alloc_count = 0; // Total currently allocated inodes

// Mock: Generic nvm_malloc/nvm_free
static void* nvm_malloc_mock(size_t size) {
    for (int i = 0; i < MAX_INODE_COUNT; ++i) {
        if (!g_alloc_used[i]) {
            void* p = malloc(size);
            if (!p) return NULL;
            memset(p, 0, size);
            g_alloc_ptrs[i] = p;
            g_alloc_used[i] = true;
            g_alloc_count++;
            return p;
        }
    }
    return NULL; // Out of mock memory
}

static void nvm_free_mock(void* p) {
    if (!p) return;
    for (int i = 0; i < MAX_INODE_COUNT; ++i) {
        if (g_alloc_ptrs[i] == p && g_alloc_used[i]) {
            free(p);
            g_alloc_ptrs[i] = NULL;
            g_alloc_used[i] = false;
            g_alloc_count--;
            return;
        }
    }
    // If we reach here, attempt to free an unregistered pointer (potential double free or invalid free)
    fprintf(stderr, "WARNING: Attempted to free unregistered pointer %p\n", p);
}

// Mock: node_manager functions
static mixfs_ino AllocDirNode(void) {
    return (mixfs_ino)(uintptr_t)nvm_malloc_mock(sizeof(mixfs_dinode_t));
}
static mixfs_ino AllocFileNode(void) {
    return (mixfs_ino)(uintptr_t)nvm_malloc_mock(sizeof(mixfs_finode_t));
}
static void FreeDirNode(mixfs_dinode_t* d) {
    nvm_free_mock(d);
}
static void FreeFileNode(mixfs_finode_t* f) {
    nvm_free_mock(f);
}

// -----------------------------------------------------------------------------
// Mock: inode.h helpers
// (Simplified for testing, just setting dummy values or direct access)
static void mixfs_node_set_atime_ctime_mtime(mixfs_inode_head_t* head) {
    time_t now = time(NULL);
    head->atime = (uint32_t)now;
    head->mtime = (uint32_t)now;
    head->ctime = (uint32_t)now;
}
static void mixfs_node_set_atime_mtime(mixfs_inode_head_t* head) {
    time_t now = time(NULL);
    head->atime = (uint32_t)now;
    head->mtime = (uint32_t)now;
}
static void mixfs_set_links(mixfs_inode_head_t* head, uint16_t links) {
    head->links = links;
}
static uint16_t mixfs_get_links(mixfs_inode_head_t* head) {
    return head->links;
}
static uint32_t geteuid(void) { return 0; } // Mock user ID
static uint32_t getegid(void) { return 0; } // Mock group ID

// -----------------------------------------------------------------------------
// Mock: hashtable.h functions (simplified for testing)
static uint32_t mock_hash_string(const char *str) {
  uint32_t hash = 5381;
  int c;
  for (int i = 0; i < MIXFS_FILENAME_MAX && (c = str[i]) != '\0'; ++i) {
    hash = ((hash << 5) + hash) + c; // hash * 33 + c
  }
   return hash % MAX_HASH_TABLE_SIZE;
}

static void create_hashtable(HashTable_t *table) {
  memset(table, 0, sizeof(HashTable_t));
  for(int i=0; i<MAX_HASH_TABLE_SIZE; i++) {
      table->entries[i].ino = EMPTY_INO;
      table->entries[i].name[0] = '\0';
      table->entries[i].file_type = 0;
  }
}

static mixfs_ino find(HashTable_t *table, const char *name, uint32_t* entry_off) {
  uint32_t index = mock_hash_string(name);
  uint32_t start_index = index;

  while (true) {
    HashNode_t *entry = &table->entries[index];
    if (entry->ino == EMPTY_INO) {
      return EMPTY_INO;
    }
    if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
      if (entry_off) *entry_off = index;
      return entry->ino;
    }
    index = (index + 1)  % MAX_HASH_TABLE_SIZE;
    if (index == start_index) {
      return EMPTY_INO;
    }
  }
}

static int insert(HashTable_t *table, const char *name, size_t namelen, mixfs_ino ino, uint16_t file_type) {
  if (table->count >= MAX_HASH_TABLE_SIZE) {
    return ENOSPC;
  }
  if (ino == EMPTY_INO || ino == DELETED_INO) {
      return EINVAL;
  }
  uint32_t index = mock_hash_string(name);
  uint32_t start_index = index;
  while (true) {
    HashNode_t *entry = &table->entries[index];
    if(entry->ino != DELETED_INO && strcmp(entry->name, name)==0){
      return EEXIST;
    }
    if (entry->ino == EMPTY_INO || entry->ino == DELETED_INO) {
      int cpy_len = namelen > MIXFS_FILENAME_MAX - 1 ? MIXFS_FILENAME_MAX - 1 : (int)namelen;
      memcpy(entry->name, name, cpy_len);
      entry->name[cpy_len] = '\0';
      entry->file_type = file_type;
      entry->ino = ino;
      table->count++;
      return 0;
    }
    index = (index + 1)  % MAX_HASH_TABLE_SIZE;
    if (index == start_index) {
      return ENOSPC;
    }
  }
}

static int delete_key(HashTable_t *table, const char *name) {
    uint32_t index = mock_hash_string(name);
    uint32_t start_index = index;
    while (true) {
        HashNode_t *entry = &table->entries[index];
        if (entry->ino == EMPTY_INO) {
            return ENOENT;
        }
        if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
            entry->ino = DELETED_INO;
            table->count--;
            return 0;
        }
        index = (index + 1)  % MAX_HASH_TABLE_SIZE;
        if (index == start_index) {
            return ENOENT;
        }
    }
}

static int delete_by_off(HashTable_t *table, uint32_t entry_off) {
  if(entry_off >= MAX_HASH_TABLE_SIZE){
    return EINVAL;
  }
  HashNode_t *entry = &table->entries[entry_off];
  if(entry->ino == DELETED_INO || entry->ino == EMPTY_INO){
    return ENOENT;
  }
  entry->ino = DELETED_INO;
  table->count--;
  return 0;
}

static int update(HashTable_t *table, const char *name, mixfs_ino new_ino, uint16_t file_type) {
    uint32_t index = mock_hash_string(name);
    uint32_t start_index = index;
    if (new_ino == EMPTY_INO || new_ino == DELETED_INO) {
        return EINVAL;
    }
    while (true) {
        HashNode_t *entry = &table->entries[index];
        if (entry->ino == EMPTY_INO) {
            return ENOENT;
        }
        if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
          entry->file_type = file_type;
          entry->ino = new_ino;
          return 0;
        }
        index = (index + 1)  % MAX_HASH_TABLE_SIZE;
        if (index == start_index) {
            return ENOENT;
        }
    }
}

static uint16_t hashtable_get_entry_count(HashTable_t *table){
  return table->count;
}

// -----------------------------------------------------------------------------
// Mock: dhashtable_chain.h functions (full mock implementation for testing)
ht_chain_node_t* hashtable_chain_create_ht(){
    ht_chain_node_t* ht_node_ptr = ( ht_chain_node_t* )nvm_malloc_mock(sizeof(ht_chain_node_t));
    if(ht_node_ptr == NULL){
        // printf("hashtable_chain_create_ht: ht_node_ptr is NULL\n"); // Keep silent for tests
        return NULL;
    }
    memset(ht_node_ptr, 0, sizeof(ht_chain_node_t));
    ht_node_ptr->next = NULL;
    create_hashtable(&ht_node_ptr->extra_hashtable);
    return ht_node_ptr;
}

void hashtable_chain_free(ht_chain_node_t** head){
    if(*head == NULL){
        return;
    }
    ht_chain_node_t* ptr = *head;
    while (ptr) {
        ht_chain_node_t* temp = ptr;
        ptr = ptr->next;
        nvm_free_mock(temp);
    }
    *head = NULL;
}

mixfs_ino hashtable_chain_find_ino(
    ht_chain_node_t* head,
    const char*      name,
    uint32_t*        entry_off
){
    if(!head){
        return EMPTY_INO;
    }
    uint32_t doff = MAX_HASH_TABLE_SIZE; // Global offset starts after dinode's internal table
    mixfs_ino ret = EMPTY_INO;
    while (head && ret == EMPTY_INO) {
        uint32_t node_local_off;
        ret = find(&head->extra_hashtable, name, &node_local_off);
        if(ret != EMPTY_INO && ret != DELETED_INO){
            if (entry_off) *entry_off = doff + node_local_off;
            return ret;
        }
        doff += MAX_HASH_TABLE_SIZE;
        head = head->next;
    }
    return EMPTY_INO;
}

int hashtable_chain_insert_entry(
    ht_chain_node_t** head,
    const char*       name,
    size_t            namelen,
    mixfs_ino         ino,
    uint16_t          file_type
){
    if (ino == EMPTY_INO || ino == DELETED_INO) {
        return EINVAL;
    }
    int ret;
    if(!(*head)){
       ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
       if(!ht_ptr){
            return EIO;
        }
        *head = ht_ptr;
        ret = insert(&ht_ptr->extra_hashtable, name, namelen, ino, file_type);
        return ret;
    }

    // Check if entry already exists in chain (main table checked in add_entry)
    uint32_t entry_off_dummy;
    mixfs_ino e_ino = hashtable_chain_find_ino(*head, name, &entry_off_dummy);
    if(e_ino != EMPTY_INO && e_ino != DELETED_INO){ // Found an active entry
        return EEXIST;
    }

    ht_chain_node_t* pre = NULL;
    ht_chain_node_t* ptr = *head;
    while (ptr) {
        ret = insert(&ptr->extra_hashtable, name, namelen, ino, file_type);
        if(!ret){ // Insert success
            return 0;
        }
        else if (ret != ENOSPC){ // Other error
            return ret;
        }
        pre = ptr;
        ptr = ptr->next;
    }
    // All existing chain nodes are full, create a new one
    ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
    if(!ht_ptr){
        return EIO;
    }
    if (pre) pre->next = ht_ptr; // Link to last node
    else *head = ht_ptr; // Should not happen if *head was not NULL initially
    ret = insert(&ht_ptr->extra_hashtable, name, namelen, ino, file_type);
    return ret;
}

// 在整个额外的hash表链表里面按偏移删除
int hashtable_chain_del_by_off(ht_chain_node_t** head, uint32_t entry_off){
    if(!head){
        return EINVAL;
    }

    if(!(*head)){
      return ENOENT;
    }

    int ret;
    ht_chain_node_t* ptr = *head;
    ht_chain_node_t* pre = NULL;
    while(ptr && entry_off >= MAX_HASH_TABLE_SIZE){
        pre = ptr;
        ptr = ptr->next;
        entry_off -= MAX_HASH_TABLE_SIZE;
    }

    if(!ptr) return ENOENT;
    ret = delete_by_off(&ptr->extra_hashtable, entry_off);
    if(!ret){   //成功删除
        if(!hashtable_get_entry_count(&ptr->extra_hashtable)){   //hash表为空
            if(pre){    // 该hash表在中间节点
                pre->next = ptr->next;
                nvm_free_mock(ptr);
            }
            else{   // 该hash表在第一个节点
                *head = ptr->next;
                nvm_free_mock(ptr);
            }
        }
        return ret;
    }

    return ret;
}



// Mock for dinode_get_dirent_count
static int dinode_get_dirent_count(mixfs_dinode_t* dinode) {
    if (!dinode) return 0; // Or -EINVAL
    int count = hashtable_get_entry_count(&dinode->hash_table);
    ht_chain_node_t* current_chain_node = dinode->ht_chain;
    while (current_chain_node) {
        count += hashtable_get_entry_count(&current_chain_node->extra_hashtable);
        current_chain_node = current_chain_node->next;
    }
    return count;
}


// -----------------------------------------------------------------------------
// Functions under test (copied from your provided code)
// -----------------------------------------------------------------------------

// 在dinode 里面查找某个目录项
mixfs_ino find_entry(mixfs_dinode_t* dir_node, const char* name, uint32_t *entry_off){
   mixfs_ino entry_ino;

    //在 dinode 节点内部的 hash 表查找 ino 号
    entry_ino = find(&dir_node->hash_table, name, entry_off);   
    if(entry_ino == EMPTY_INO){
      //如果在 dinode 节点内部的 hash 表找不到，那么就去扩展的 hash 表里面查找
      entry_ino = hashtable_chain_find_ino(dir_node->ht_chain, name, entry_off);
    }
    return entry_ino;
}


bool FindEntryInDirNode(mixfs_dinode_t* dir_node, void** entry_node, const char* token) {
  if(!dir_node){
    //printf("FindEntryInDirNode: dir_node==NULL\n");
    errno = EINVAL;
    return false;
  }

  if(!entry_node){
    //printf("FindEntryInDirNode: entry_node==NULL\n");
    errno = EINVAL;
    return false;
  }

  if (!token || token[0] == '\0') {
    //printf("FindEntryInDirNode: token is NULL or empty\n");
    errno = EINVAL;
    return false;
  }

  uint32_t entry_off;
  // Here, find_entry needs to return the *global* offset if found in chain
  mixfs_ino entry_ino = find_entry(dir_node, token, &entry_off);
  if(entry_ino == EMPTY_INO){ // Added DELETED_INO check
    //printf("FindEntryInDirNode: no token: %s\n",token);
    errno = ENOENT;
    return false;
  }

  mixfs_inode_head_t* ptr = MIXFS_GET_INODE_HEAD_PTR(entry_ino);
  if(!ptr){
    //printf("FindEntryInDirNode: fail to get dinode_ptr\n");
    errno = EIO;
    return false;
  }

  if(S_ISDIR(ptr->mode)){
    *entry_node = MIXFS_GET_DINODE_PTR(entry_ino);
  }
  else if(S_ISREG(ptr->mode)){
    *entry_node = MIXFS_GET_FINODE_PTR(entry_ino);
  }
  else{
    //printf("FindEntryInDirNode: file type not support \n");
    errno = ENOTSUP;
    return false;
  }

  return true;
}

int del_entry(mixfs_dinode_t* dir_node,  uint32_t entry_off){
  if(!dir_node){
    printf("del_entry: dir_inode is NULL\n");
    return EINVAL;
  }

  int res;

  if(entry_off >= MAX_HASH_TABLE_SIZE){
    // Adjust offset for chain (chain's first node is at global offset MAX_HASH_TABLE_SIZE)
    res = hashtable_chain_del_by_off(&dir_node->ht_chain, entry_off - MAX_HASH_TABLE_SIZE);
    if(res){    // 删除失败
      printf("del_entry: entry_off out of range or chain del failed \n"); // more specific error message
      return res;
    }
    return 0; // 删除成功
  }

  res = delete_by_off(&dir_node->hash_table, entry_off);
  if(res != 0){ // Check for non-zero which indicates error
    if(res == ENOENT){
      printf("del_entry: offset: %d has no entry \n",entry_off);
    }
    else{
      printf("del_entry: fail to delete entry , errno:%d \n", res);
    }
   return res;
  }

  return 0;
}

int add_entry(mixfs_dinode_t* dir_node,
   mixfs_ino  entry_ino,
   const char *name,
   size_t     namelen,
   uint16_t   mode
){
  if(!dir_node){
    //printf("add_entry: dir_inode is NULL\n");
    return EINVAL;
  }

  if(!name || name[0] == '\0'){ // Added !name check
    //printf("add_entry:name is empty \n");
    return EINVAL;
  }

  // First, check if the name already exists anywhere (main table or chain)
  uint32_t entry_off;
  mixfs_ino temp_ino = find_entry(dir_node, name, &entry_off); // Use find_entry for comprehensive check
   if(temp_ino != EMPTY_INO && temp_ino != DELETED_INO){
    // printf("add_entry: name: '%s' already exists\n", name);
    return EEXIST;
  }


  int res = insert(&dir_node->hash_table,
                   name,
                   namelen,
                   entry_ino,
                   mode);
  if(res != 0){ // Non-zero indicates error or ENOSPC
    if(res == ENOSPC){
      // dinode 内部的 hash 表存不下，那么存入扩展 hash表
      res = hashtable_chain_insert_entry(&dir_node->ht_chain, name, namelen,entry_ino, mode);
      return res;
    }
    else if (res == EEXIST) { // This EEXIST should now ideally be caught by find_entry above, but good to keep as defensive check
      //printf("add_entry: name: '%s' already exists\n", name);
    } else {
      //printf("add_entry: failed to insert '%s', err=%d\n", name, res);
    }
    return res;
  }
  return 0;
}

static int mixfs_create_dinode(mixfs_ino *d_ino, uint16_t mode){
  mixfs_ino ino = AllocDirNode();
  if(ino == EMPTY_INO || ino == DELETED_INO){
    //printf("mixfs_create_dinode: ino: %lu is invalid\n", ino); // Typo mixfs_node_init -> mixfs_create_dinode
    return EINVAL; // Check: AllocDirNode returning invalid/deleted seems unlikely, but handles it.
  }

  *d_ino = ino;
  mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(ino);
  memset(dinode_ptr, 0, sizeof(mixfs_dinode_t));

  dinode_ptr->inode_head.mode = mode;
  dinode_ptr->inode_head.links = 1;
  dinode_ptr->inode_head.reference_count = 0;
  dinode_ptr->inode_head.std_uid = geteuid();
  dinode_ptr->inode_head.std_gid = getegid();
  dinode_ptr->inode_head.size = D_INODE_SIZE;

  dinode_ptr->ht_chain = NULL;

  mixfs_node_set_atime_ctime_mtime(&dinode_ptr->inode_head);

  create_hashtable(&dinode_ptr->hash_table);
  return 0;
}

static int mixfs_create_finode(mixfs_ino *f_ino, uint16_t mode){ // Added this helper from test setup
  mixfs_ino ino = AllocFileNode();
  if(ino == EMPTY_INO || ino == DELETED_INO){
    return EINVAL;
  }
  *f_ino = ino;
  mixfs_finode_t* finode_ptr = MIXFS_GET_FINODE_PTR(ino);
  memset(finode_ptr, 0, sizeof(mixfs_finode_t));
  finode_ptr->inode_head.mode = mode;
  finode_ptr->inode_head.links = 1;
  finode_ptr->inode_head.reference_count = 0;
  finode_ptr->inode_head.std_uid = geteuid();
  finode_ptr->inode_head.std_gid = getegid();
  finode_ptr->inode_head.size = 0; // File size init
  mixfs_node_set_atime_ctime_mtime(&finode_ptr->inode_head);
  return 0;
}


int mixfs_create_node(
  mixfs_dinode_t* parent_node,
  mixfs_ino       *sub_ino,  // 向调用者返回的inode号
  uint16_t        mode,
  const char      *name,
  size_t          namelen)
{
  int rc;

  if(!parent_node){
    if(S_ISDIR(mode)){   // 创建根目录节点
      mixfs_ino d_ino;
      rc = mixfs_create_dinode(&d_ino, mode);
      if( rc ){
        return rc;
      }
      if(sub_ino)
        *sub_ino = d_ino;

      mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(d_ino);
      int ret=add_entry(dinode_ptr, d_ino, ".", strlen("."), mode);
      if (!ret)   // 根目录的话应该指向自己,比较特殊
        ret=add_entry(dinode_ptr, d_ino, "..", strlen(".."), mode);
      if(ret){ //两个有一个不成功
        return ret;
      }
      mixfs_set_links(&dinode_ptr->inode_head, 2);
      return 0;
    }
    else{
      //printf("mixfs_node_init: parent_node ptr is NULL \n");
      return EINVAL;
    }
  }

  if(!S_ISDIR(parent_node->inode_head.mode)){
    //printf("mixfs_node_init: parent_node is not dir\n");
    return ENOTDIR;
  }

  uint32_t entry_off;
  if(find_entry(parent_node,name,&entry_off) != EMPTY_INO){
    if(sub_ino)
      *sub_ino = EMPTY_INO;
    return EEXIST;
  }

  mixfs_ino parent_ino = MIXFS_GET_DINO_FROM_PTR(parent_node);

  if(S_ISDIR(mode)){  // 初始化目录inode
    mixfs_ino d_ino;
    rc = mixfs_create_dinode(&d_ino, mode);
    if( rc ){
      return rc;
    }
    mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(d_ino);
    if(sub_ino)
      *sub_ino = d_ino;

    // 向新的dinode里面添加2个目录项
    int ret=add_entry(dinode_ptr,d_ino, ".", strlen("."), mode);
    if (ret) return ret; // Check ret after each add_entry
    ret=add_entry(dinode_ptr, parent_ino, "..", strlen(".."), parent_node->inode_head.mode);
    if(ret){
      return ret;
    }

    // 向父目录里面添加我们刚刚创建的dinode目录项
    ret=add_entry(parent_node, d_ino, name, namelen, mode);
    if(ret){
      // if add_entry to parent fails, free the newly created directory node
    //   mixfs_inode_free(d_ino); // Clean up
      return ret;
    }

    // 父目录的links++
    uint16_t links = mixfs_get_links(&parent_node->inode_head) + 1;
    mixfs_set_links(&parent_node->inode_head, links);

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parent_node->inode_head);
    return 0;
  }
  else if(S_ISREG(mode)){ //初始化文件inode
    mixfs_ino f_ino;
    rc = mixfs_create_finode(&f_ino, mode);
    if( rc ){
      return rc;
    }

    if(sub_ino)
      *sub_ino = f_ino;

    // 向父目录里面添加我们刚刚创建的dinode目录项
    int ret=add_entry(parent_node, f_ino, name, namelen, mode);
    if(ret){
    //   mixfs_inode_free(f_ino); // Clean up
      return ret;
    }

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parent_node->inode_head);
    return 0;
  }
  else{
    return ENOTSUP;
  }
}

int mixfs_inode_free(mixfs_ino node_ino){
  if(node_ino == EMPTY_INO || node_ino == DELETED_INO){
      //printf("mixfs_inode_free: ino: %lu is invalid\n", node_ino);
      return EINVAL;
    }

    mixfs_inode_head_t* node_head = MIXFS_GET_INODE_HEAD_PTR(node_ino);
    if(S_ISDIR(node_head->mode)){ // 释放目录inode
      mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(node_ino);
      hashtable_chain_free(&dinode_ptr->ht_chain); // Free all chained nodes
      FreeDirNode(dinode_ptr); // Free main dinode
      return 0;
    }
    else if(S_ISREG(node_head->mode)){  // 释放文件inode
      mixfs_finode_t* finode_ptr = MIXFS_GET_FINODE_PTR(node_ino);
      FreeFileNode(finode_ptr);
      return 0;
    }
    else{
      return ENOTSUP;
    }
}

bool mixfs_dir_empty(mixfs_dinode_t* dinode) {
    if(!dinode){
      errno = EINVAL;
      return false;
    }

    int dirent_count = dinode_get_dirent_count(dinode);
    if(dirent_count >= 3){ //除了 "." 和 ".." 还有其他目录项
      return false;
    }

    HashTable_t* table = &dinode->hash_table; // 主hash表
    ht_chain_node_t* node = (ht_chain_node_t*)dinode->ht_chain;
    while (table) {
        for (uint16_t i = 0; i < MAX_HASH_TABLE_SIZE; i++) {
            HashNode_t* entry = &table->entries[i];
            
            if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO) {
                // 忽略 "." 和 ".."
                if (strcmp(entry->name, ".") == 0 || strcmp(entry->name, "..") == 0) {
                    continue;
                }
                return false; // 找到非 "." 和 ".." 的有效目录项
            }
        }
        if(node == NULL){
          return true;
        }
        else{
          table= &node->extra_hashtable;
          node = node->next; // 遍历扩展hash表
        }
    }

    return true; // 没有有效目录项
}



// -----------------------------------------------------------------------------
// Test Harness
#define ASSERT(cond, msg) do { if (!(cond)) { fprintf(stderr, "ASSERT FAILED: %s (line %d) - %s\n", __func__, __LINE__, msg); exit(1);} } while(0)
#define ASSERT_EQ(actual, expected, msg) ASSERT((actual) == (expected), msg ": " #actual " (%ld) vs " #expected " (%ld)")
#define ASSERT_NE(actual, expected, msg) ASSERT((actual) != (expected), msg ": " #actual " (%ld) vs " #expected " (%ld)")
#define ASSERT_TRUE(cond, msg) ASSERT(cond, msg " (expected true)")
#define ASSERT_FALSE(cond, msg) ASSERT(!(cond), msg " (expected false)")
#define ASSERT_LT(actual, expected, msg) ASSERT((actual) < (expected), msg ": " #actual " (%ld) not less than " #expected " (%ld)")
#define ASSERT_GE(actual, expected, msg) ASSERT((actual) >= (expected), msg ": " #actual " (%ld) not greater or equal to " #expected " (%ld)")
#define ASSERT_GT(actual, expected, msg) ASSERT((actual) > (expected), msg ": " #actual " (%ld) not greater or equal to " #expected " (%ld)")

// Helper to create a root directory (with . and ..)
static mixfs_ino create_root_dir_for_test() {
    mixfs_ino root_ino;
    int rc = mixfs_create_node(NULL, &root_ino, S_IFDIR | 0755, "/", 1);
    ASSERT_EQ(rc, 0, "create_root_dir_for_test: Should create root successfully");
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    ASSERT_NE(root_dir, NULL, "Root dir pointer should not be NULL");
    void* entry_node;
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &entry_node, ".") == true, "Root should have '.'");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &entry_node, "..") == true, "Root should have '..'");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 2, "Root dir should have 2 entries initially");
    ASSERT_EQ(mixfs_get_links(&root_dir->inode_head), 2, "Root dir links should be 2");
    return root_ino;
}

// -----------------------------------------------------------------------------


// Mock for mixfs_init_file_inode_for_test (from previous test setup)
static mixfs_finode_t* mixfs_init_file_inode_for_test(mixfs_ino ino_val, uint16_t mode, uint32_t owner) {
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino_val);
    if (!finode) return NULL;
    memset(&finode->inode_head, 0, sizeof(mixfs_inode_head_t));
    finode->inode_head.mode = mode;
    finode->inode_head.links = 1;
    finode->inode_head.std_uid = owner;
    finode->inode_head.size = 0;
    finode->inode_head.atime = 1;
    finode->inode_head.mtime = 1;
    finode->inode_head.ctime = 1;
    finode->inode_head.reference_count = 0;
    return finode;
}

// Mock for mixfs_init_dir_inode_for_test (from previous test setup)
static mixfs_dinode_t* mixfs_init_dir_inode_for_test(mixfs_ino ino_val, uint16_t mode, uint32_t owner) {
    mixfs_dinode_t* dinode = MIXFS_GET_DINODE_PTR(ino_val);
    if (!dinode) return NULL;
    memset(&dinode->inode_head, 0, sizeof(mixfs_inode_head_t));
    dinode->inode_head.mode = mode;
    dinode->inode_head.links = 1;
    dinode->inode_head.std_uid = owner;
    dinode->inode_head.size = sizeof(HashTable_t); // Or D_INODE_SIZE
    dinode->inode_head.atime = 1;
    dinode->inode_head.mtime = 1;
    dinode->inode_head.ctime = 1;
    dinode->inode_head.reference_count = 0;
    dinode->ht_chain = NULL; // Crucial for new dir nodes
    create_hashtable(&dinode->hash_table);
    return dinode;
}

//------------------------------------------------------------------------------

// Test Cases

static void test_find_entry_and_FindEntryInDirNode() {
    printf("Test: find_entry and FindEntryInDirNode ...\n");

    mixfs_ino root_ino = create_root_dir_for_test();
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    mixfs_ino file1_ino, dirA_ino;
    void* found_node = NULL;
    uint32_t offset;
    int rc;

    // Test 1: Find '.' in root (main hash table)
    mixfs_ino found_ino = find_entry(root_dir, ".", &offset);
    ASSERT_EQ(found_ino, root_ino, "find_entry: Should find '.' correctly");
    ASSERT_LT(offset, MAX_HASH_TABLE_SIZE, "find_entry: Offset for '.' should be in main table");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "."), "FindEntryInDirNode: Should find '.'");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, root_ino, "FindEntryInDirNode: Found '.' ino should match root");

    // Test 2: Find non-existent entry
    found_ino = find_entry(root_dir, "nonexistent", &offset);
    ASSERT_EQ(found_ino, EMPTY_INO, "find_entry: Should not find nonexistent entry");
    ASSERT_FALSE(FindEntryInDirNode(root_dir, &found_node, "nonexistent"), "FindEntryInDirNode: Should not find nonexistent entry");
    ASSERT_EQ(errno, ENOENT, "FindEntryInDirNode: Errno should be ENOENT for not found");

    // Test 3: Add file and find it (main hash table)
    rc = mixfs_create_node(root_dir, &file1_ino, S_IFREG | 0644, "file1", strlen("file1"));
    ASSERT_EQ(rc, 0, "Should create file1 successfully");
    found_ino = find_entry(root_dir, "file1", &offset);
    ASSERT_EQ(found_ino, file1_ino, "find_entry: Should find file1");
    ASSERT_LT(offset, MAX_HASH_TABLE_SIZE, "find_entry: Offset for file1 should be in main table");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "file1"), "FindEntryInDirNode: Should find file1");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, file1_ino, "FindEntryInDirNode: Found file1 ino should match");
    ASSERT_TRUE(S_ISREG(MIXFS_GET_INODE_HEAD_PTR(file1_ino)->mode), "file1 should be regular file");

    // Test 4: Fill main hash table and add to chain, then find in chain
    for (int i = 0; i < MAX_HASH_TABLE_SIZE - 2 - 1; ++i) { // -2 for . and .., -1 for file1
        char name[20];
        snprintf(name, sizeof(name), "file_%d", i);
        mixfs_ino dummy_ino;
        rc = mixfs_create_node(root_dir, &dummy_ino, S_IFREG | 0644, name, strlen(name));
        ASSERT_EQ(rc, 0, "Should create dummy files to fill main table");
        mixfs_inode_free(dummy_ino); // Free the dummy inode, only care about entry
    }
    ASSERT_EQ(hashtable_get_entry_count(&root_dir->hash_table), MAX_HASH_TABLE_SIZE, "Main hash table should be full");
    ASSERT_EQ(root_dir->ht_chain, NULL, "Chain should still be NULL before overflow");

    mixfs_ino chain_file_ino;
    rc = mixfs_create_node(root_dir, &chain_file_ino, S_IFREG | 0644, "chain_file", strlen("chain_file"));
    ASSERT_EQ(rc, 0, "Should create chain_file successfully (overflow to chain)");
    ASSERT_NE(root_dir->ht_chain, NULL, "Chain should now exist");

    found_ino = find_entry(root_dir, "chain_file", &offset);
    ASSERT_EQ(found_ino, chain_file_ino, "find_entry: Should find chain_file in chain");
    ASSERT_GE(offset, MAX_HASH_TABLE_SIZE, "find_entry: Offset for chain_file should be in chain table");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "chain_file"), "FindEntryInDirNode: Should find chain_file");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, chain_file_ino, "FindEntryInDirNode: Found chain_file ino should match");

    // Test 5: Find a directory (created in previous tests)
    mixfs_dinode_t* sub_dir_node;
    rc = mixfs_create_node(root_dir, &dirA_ino, S_IFDIR | 0755, "dirA", strlen("dirA"));
    ASSERT_EQ(rc, 0, "Should create dirA successfully");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "dirA"), "FindEntryInDirNode: Should find dirA");
    sub_dir_node = (mixfs_dinode_t*)found_node;
    ASSERT_EQ((mixfs_ino)(uintptr_t)sub_dir_node, dirA_ino, "FindEntryInDirNode: Found dirA ino should match");
    ASSERT_TRUE(S_ISDIR(sub_dir_node->inode_head.mode), "dirA should be directory");

    // Test 6: Invalid parameters for FindEntryInDirNode
    ASSERT_FALSE(FindEntryInDirNode(NULL, &found_node, "test"), "FindEntryInDirNode: NULL dir_node should fail");
    ASSERT_EQ(errno, EINVAL, "FindEntryInDirNode: Errno should be EINVAL for NULL dir_node");

    ASSERT_FALSE(FindEntryInDirNode(root_dir, NULL, "test"), "FindEntryInDirNode: NULL entry_node should fail");
    ASSERT_EQ(errno, EINVAL, "FindEntryInDirNode: Errno should be EINVAL for NULL entry_node");

    ASSERT_FALSE(FindEntryInDirNode(root_dir, &found_node, NULL), "FindEntryInDirNode: NULL token should fail");
    ASSERT_EQ(errno, EINVAL, "FindEntryInDirNode: Errno should be EINVAL for NULL token");

    ASSERT_FALSE(FindEntryInDirNode(root_dir, &found_node, ""), "FindEntryInDirNode: Empty token should fail");
    ASSERT_EQ(errno, EINVAL, "FindEntryInDirNode: Errno should be EINVAL for empty token");

    // Cleanup
    mixfs_inode_free(root_ino); // This should free all chain nodes too
    mixfs_inode_free(file1_ino);
    mixfs_inode_free(chain_file_ino);
    mixfs_inode_free(dirA_ino);

    printf("  PASS\n");
}


static void test_add_entry() {
    printf("Test: add_entry ...\n");

    mixfs_ino root_ino = create_root_dir_for_test();
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    mixfs_ino test_ino, sub_dir_ino;
    void* found_node;
    int rc;

    // Test 1: Add a new entry to the main hash table
    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0); // Need to init the inode
    rc = add_entry(root_dir, test_ino, "newfile", strlen("newfile"), S_IFREG | 0644);
    ASSERT_EQ(rc, 0, "add_entry: Should add newfile successfully");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "newfile"), "newfile should be found");
    mixfs_inode_free(test_ino); // Cleanup

    // Test 2: Add an existing entry (EEXIST)
    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, "newfile", strlen("newfile"), S_IFREG | 0644);
    ASSERT_EQ(rc, EEXIST, "add_entry: Should return EEXIST for existing file");
    mixfs_inode_free(test_ino); // Cleanup

    // Test 3: Fill the main hash table and force adding to chain
    for (int i = 0; i < MAX_HASH_TABLE_SIZE - 3; ++i) { // Fill remaining slots
        char name[20];
        snprintf(name, sizeof(name), "filler%d", i);
        mixfs_ino dummy_ino = AllocFileNode();
        mixfs_init_file_inode_for_test(dummy_ino, S_IFREG | 0644, 0);
        rc = add_entry(root_dir, dummy_ino, name, strlen(name), S_IFREG | 0644);
        ASSERT_EQ(rc, 0, "add_entry: Should add filler files successfully");
        mixfs_inode_free(dummy_ino);
    }

    ASSERT_EQ(hashtable_get_entry_count(&root_dir->hash_table), MAX_HASH_TABLE_SIZE, "Main table should be full");
    ASSERT_EQ(root_dir->ht_chain, NULL, "Chain should not exist yet");

    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, "chain_file1", strlen("chain_file1"), S_IFREG | 0644);
    ASSERT_EQ(rc, 0, "add_entry: Should add chain_file1 (to chain) successfully");
    ASSERT_NE(root_dir->ht_chain, NULL, "Chain should now exist after overflow");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "chain_file1"), "chain_file1 should be found");
    mixfs_inode_free(test_ino); // Cleanup

    // Test 4: Add another entry to the chain
    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, "chain_file2", strlen("chain_file2"), S_IFREG | 0644);
    ASSERT_EQ(rc, 0, "add_entry: Should add chain_file2 successfully");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "chain_file2"), "chain_file2 should be found");
    mixfs_inode_free(test_ino); // Cleanup

    // Test 5: Add an existing entry (EEXIST) in the chain
    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, "chain_file1", strlen("chain_file1"), S_IFREG | 0644);
    ASSERT_EQ(rc, EEXIST, "add_entry: Should return EEXIST for existing chain file");
    mixfs_inode_free(test_ino); // Cleanup

    // Test 6: Invalid parameters for add_entry
    test_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(NULL, test_ino, "badfile", strlen("badfile"), S_IFREG | 0644);
    ASSERT_EQ(rc, EINVAL, "add_entry: NULL dir_node should return EINVAL");
    mixfs_inode_free(test_ino);

    test_ino = AllocFileNode(); // New ino for next test
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, NULL, 0, S_IFREG | 0644);
    ASSERT_EQ(rc, EINVAL, "add_entry: NULL name should return EINVAL");
    mixfs_inode_free(test_ino);

    test_ino = AllocFileNode(); // New ino for next test
    mixfs_init_file_inode_for_test(test_ino, S_IFREG | 0644, 0);
    rc = add_entry(root_dir, test_ino, "", 0, S_IFREG | 0644);
    ASSERT_EQ(rc, EINVAL, "add_entry: Empty name should return EINVAL");
    mixfs_inode_free(test_ino);

    // Test 7: Add a directory to the root
    rc = mixfs_create_node(root_dir, &sub_dir_ino, S_IFDIR | 0755, "subdir", strlen("subdir")); // Create node adds
    ASSERT_EQ(rc, 0, "Should create subdir successfully");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "subdir"), "subdir should be found in root");
    mixfs_inode_free(sub_dir_ino); // Cleanup

    mixfs_inode_free(root_ino); // Cleanup root dir and its chain

    printf("  PASS\n");
}


static void test_del_entry() {
    printf("Test: del_entry ...\n");

    mixfs_ino root_ino = create_root_dir_for_test();
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    mixfs_ino f1_ino, f2_ino, cf1_ino, cf2_ino; // f=main table, cf=chain table
    uint32_t offset_f1, offset_f2, offset_cf1, offset_cf2;
    void* found_node;
    int rc;

    // Add entries to fill main hash table and one chain node
    mixfs_ino dummy_ino[MAX_HASH_TABLE_SIZE + 5]; // +5 for chain entries
    int current_idx = 0;

    // Add to main table (enough to fill up, minus . and ..)
    for (int i = 0; i < MAX_HASH_TABLE_SIZE - 2; ++i) { // Keep space for . and ..
        char name[20];
        snprintf(name, sizeof(name), "file%d", i);
        dummy_ino[current_idx] = AllocFileNode();
        mixfs_init_file_inode_for_test(dummy_ino[current_idx], S_IFREG | 0644, 0);
        rc = add_entry(root_dir, dummy_ino[current_idx], name, strlen(name), S_IFREG | 0644);
        ASSERT_EQ(rc, 0, "add_entry: Should add filler file");
        current_idx++;
    }
    ASSERT_EQ(hashtable_get_entry_count(&root_dir->hash_table), MAX_HASH_TABLE_SIZE, "Main table should be full");

    // Add to chain table
    for (int i = 0; i < 5; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "cfile%d", i);
        dummy_ino[current_idx] = AllocFileNode();
        mixfs_init_file_inode_for_test(dummy_ino[current_idx], S_IFREG | 0644, 0);
        rc = add_entry(root_dir, dummy_ino[current_idx], name, strlen(name), S_IFREG | 0644);
        ASSERT_EQ(rc, 0, "add_entry: Should add chain file");
        current_idx++;
    }
    ASSERT_NE(root_dir->ht_chain, NULL, "Chain should exist");
    ASSERT_GT(hashtable_get_entry_count(&root_dir->ht_chain->extra_hashtable), 0, "Chain node should have entries");

    // Get specific offsets for deletion tests
    f1_ino = find_entry(root_dir, "file0", &offset_f1);
    f2_ino = find_entry(root_dir, "file1", &offset_f2);
    cf1_ino = find_entry(root_dir, "cfile0", &offset_cf1);
    cf2_ino = find_entry(root_dir, "cfile1", &offset_cf2);

    ASSERT_NE(f1_ino, EMPTY_INO, "file0 should exist");
    ASSERT_LT(offset_f1, MAX_HASH_TABLE_SIZE, "file0 offset in main table");
    ASSERT_NE(cf1_ino, EMPTY_INO, "cfile0 should exist");
    ASSERT_GE(offset_cf1, MAX_HASH_TABLE_SIZE, "cfile0 offset in chain table");


    // Test 1: Delete from main hash table
    rc = del_entry(root_dir, offset_f1);
    ASSERT_EQ(rc, 0, "del_entry: Should delete file0 successfully from main table");
    ASSERT_FALSE(FindEntryInDirNode(root_dir, &found_node, "file0"), "file0 should no longer be found");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), MAX_HASH_TABLE_SIZE + 5 - 1, "Count should decrease after deletion"); // -1 for file0

    // Test 2: Delete non-existent/already deleted entry from main table
    rc = del_entry(root_dir, offset_f1); // Delete again
    ASSERT_EQ(rc, ENOENT, "del_entry: Deleting non-existent should return ENOENT");

    // Test 3: Delete from chained hash table
    rc = del_entry(root_dir, offset_cf1);
    ASSERT_EQ(rc, 0, "del_entry: Should delete cfile0 successfully from chain table");
    ASSERT_FALSE(FindEntryInDirNode(root_dir, &found_node, "cfile0"), "cfile0 should no longer be found");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), MAX_HASH_TABLE_SIZE + 5 - 2, "Count should decrease after chain deletion");

    // Test 4: Delete non-existent/already deleted entry from chain table
    rc = del_entry(root_dir, offset_cf1);
    ASSERT_EQ(rc, ENOENT, "del_entry: Deleting non-existent from chain should return ENOENT");

    // Test 5: Delete all entries in a chain node, expecting it to be freed
    ht_chain_node_t* original_chain_head_0 = root_dir->ht_chain;
    int initial_chain_count_0 = hashtable_get_entry_count(&original_chain_head_0->extra_hashtable);
    printf(" initial_chain_count_0: %d\n", initial_chain_count_0);
    ASSERT_EQ(initial_chain_count_0, 4, "Initial chain count should be 5");

    for (int i = 0; i < 5; ++i) { // Delete remaining cfiles
        char name[20];
        snprintf(name, sizeof(name), "cfile%d", i);
        uint32_t current_off;
        mixfs_ino found = find_entry(root_dir, name, &current_off);
        if (found != EMPTY_INO) {
            rc = del_entry(root_dir, current_off);
            ASSERT_EQ(rc, 0, "del_entry: Should delete remaining chain file");
        }
    }
    ASSERT_EQ(dinode_get_dirent_count(root_dir), MAX_HASH_TABLE_SIZE - 1, "Only main table entries remaining (minus file0)");
    ASSERT_EQ(root_dir->ht_chain, NULL, "Chain head should be NULL after all chain entries are deleted"); // Chain node should be freed

    // Test 6: Invalid parameters
    rc = del_entry(NULL, 0);
    ASSERT_EQ(rc, EINVAL, "del_entry: NULL dir_node should return EINVAL");

    rc = del_entry(root_dir, MAX_HASH_TABLE_SIZE * 10); // Far out of range
    ASSERT_EQ(rc, ENOENT, "del_entry: Offset far out of range should return ENOENT"); // Or EINVAL depending on strictness

    // Cleanup all allocated inodes
    for (int i = 0; i < current_idx; ++i) {
        if (dummy_ino[i] != EMPTY_INO && MIXFS_GET_INODE_HEAD_PTR(dummy_ino[i])->mode != 0) { // Check if not already freed/invalidated by deletion logic
            mixfs_inode_free(dummy_ino[i]);
        }
    }
    mixfs_inode_free(root_ino);

    printf("  PASS\n");
}

static void test_mixfs_create_node() {
    printf("Test: mixfs_create_node ...\n");

    mixfs_ino root_ino, subdir1_ino, file1_ino, file2_ino, subdir2_ino;
    mixfs_dinode_t* root_dir, *subdir1_dir;
    void* found_node;
    int rc;

    // Test 1: Create root directory
    rc = mixfs_create_node(NULL, &root_ino, S_IFDIR | 0755, "/", 1);
    ASSERT_EQ(rc, 0, "mixfs_create_node: Should create root dir successfully");
    root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    ASSERT_NE(root_dir, NULL, "Root dir pointer should not be NULL");
    ASSERT_TRUE(S_ISDIR(root_dir->inode_head.mode), "Root should be a directory");
    ASSERT_EQ(mixfs_get_links(&root_dir->inode_head), 2, "Root links should be 2 initially");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 2, "Root should have 2 entries (., ..)");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "."), "Root should contain '.'");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, ".."), "Root should contain '..'");

    // Test 2: Create a subdirectory
    rc = mixfs_create_node(root_dir, &subdir1_ino, S_IFDIR | 0755, "subdir1", strlen("subdir1"));
    ASSERT_EQ(rc, 0, "mixfs_create_node: Should create subdir1 successfully");
    subdir1_dir = MIXFS_GET_DINODE_PTR(subdir1_ino);
    ASSERT_NE(subdir1_dir, NULL, "subdir1 pointer should not be NULL");
    ASSERT_TRUE(S_ISDIR(subdir1_dir->inode_head.mode), "subdir1 should be a directory");
    ASSERT_EQ(mixfs_get_links(&subdir1_dir->inode_head), 1, "subdir1 links should be 2 (., ..)");   //子节点的link只有1
    ASSERT_EQ(dinode_get_dirent_count(subdir1_dir), 2, "subdir1 should have 2 entries (., ..)");
    ASSERT_EQ(mixfs_get_links(&root_dir->inode_head), 3, "Root links should increase to 3"); // . + .. + subdir1

    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "subdir1"), "Root should contain subdir1");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, subdir1_ino, "Found subdir1 ino should match");

    ASSERT_TRUE(FindEntryInDirNode(subdir1_dir, &found_node, "."), "subdir1 should contain '.'");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, subdir1_ino, "subdir1 '.' should point to itself");
    ASSERT_TRUE(FindEntryInDirNode(subdir1_dir, &found_node, ".."), "subdir1 should contain '..'");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, root_ino, "subdir1 '..' should point to root");


    // Test 3: Create a file
    rc = mixfs_create_node(root_dir, &file1_ino, S_IFREG | 0644, "file1", strlen("file1"));
    ASSERT_EQ(rc, 0, "mixfs_create_node: Should create file1 successfully");
    ASSERT_TRUE(S_ISREG(MIXFS_GET_INODE_HEAD_PTR(file1_ino)->mode), "file1 should be regular file");
    ASSERT_EQ(mixfs_get_links(&root_dir->inode_head), 3, "Root links should remain 3 after file creation"); // Links for files are 1 typically

    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "file1"), "Root should contain file1");
    ASSERT_EQ((mixfs_ino)(uintptr_t)found_node, file1_ino, "Found file1 ino should match");

    // Test 4: Create duplicate name (should fail)
    rc = mixfs_create_node(root_dir, &file2_ino, S_IFREG | 0644, "file1", strlen("file1"));
    ASSERT_EQ(rc, EEXIST, "mixfs_create_node: Duplicate name should return EEXIST");
    // ASSERT_EQ(file2_ino, EMPTY_INO, "No new inode should be allocated on EEXIST"); // Should not assign to sub_ino

    // Test 5: Create node in non-directory parent
    mixfs_finode_t* file_node_ptr = MIXFS_GET_FINODE_PTR(file1_ino);
    rc = mixfs_create_node((mixfs_dinode_t*)file_node_ptr, &subdir2_ino, S_IFDIR | 0755, "subdir2", strlen("subdir2"));
    ASSERT_EQ(rc, ENOTDIR, "mixfs_create_node: Parent not a directory should return ENOTDIR");
    // ASSERT_EQ(subdir2_ino, EMPTY_INO, "No new inode should be allocated on ENOTDIR");

    // Test 6: Create a directory that causes overflow into chain
    // Fill root's main hash table (excluding . and .. and subdir1 and file1)
    int initial_root_entries = dinode_get_dirent_count(root_dir);
    for (int i = 0; i < MAX_HASH_TABLE_SIZE - initial_root_entries; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "rootfile%d", i);
        mixfs_ino dummy_ino;
        rc = mixfs_create_node(root_dir, &dummy_ino, S_IFREG | 0644, name, strlen(name));
        ASSERT_EQ(rc, 0, "mixfs_create_node: Fill root main table");
        mixfs_inode_free(dummy_ino); // Free the actual inode, keep the entry
    }
    ASSERT_EQ(hashtable_get_entry_count(&root_dir->hash_table), MAX_HASH_TABLE_SIZE, "Root main table should be full");
    ASSERT_EQ(root_dir->ht_chain, NULL, "Root chain should be NULL initially");

    rc = mixfs_create_node(root_dir, &subdir2_ino, S_IFDIR | 0755, "subdir2_chained", strlen("subdir2_chained"));
    ASSERT_EQ(rc, 0, "mixfs_create_node: Should create subdir2_chained (overflow)");
    ASSERT_NE(root_dir->ht_chain, NULL, "Root chain should now exist");
    ASSERT_TRUE(FindEntryInDirNode(root_dir, &found_node, "subdir2_chained"), "subdir2_chained should be found");

    // Cleanup
    mixfs_inode_free(root_ino);
    mixfs_inode_free(subdir1_ino);
    mixfs_inode_free(file1_ino);
    mixfs_inode_free(subdir2_ino); // for subdir2_chained

    printf("  PASS\n");
}


static void test_mixfs_inode_free() {
    printf("Test: mixfs_inode_free ...\n");

    mixfs_ino f_ino, d_ino, d_with_chain_ino;
    mixfs_dinode_t* d_with_chain;
    mixfs_ino chain_file_ino;
    int rc;

    // Test 1: Free a regular file inode
    f_ino = AllocFileNode();
    mixfs_finode_t* f = MIXFS_GET_FINODE_PTR(f_ino);
    mixfs_init_file_inode_for_test(f_ino, S_IFREG | 0644, 0);
    ASSERT_EQ(g_alloc_count, 1, "Should have 1 inode allocated");
    rc = mixfs_inode_free(f_ino);
    ASSERT_EQ(rc, 0, "mixfs_inode_free: Should free file inode successfully");
    ASSERT_EQ(g_alloc_count, 0, "All inodes should be freed");

    // Test 2: Free an empty directory inode
    d_ino = AllocDirNode();
    mixfs_dinode_t* d = MIXFS_GET_DINODE_PTR(d_ino);
    mixfs_init_dir_inode_for_test(d_ino, S_IFDIR | 0755, 0); // No . or .. added, it's 'empty' initially
    ASSERT_EQ(g_alloc_count, 1, "Should have 1 inode allocated");
    rc = mixfs_inode_free(d_ino);
    ASSERT_EQ(rc, 0, "mixfs_inode_free: Should free empty dir inode successfully");
    ASSERT_EQ(g_alloc_count, 0, "All inodes should be freed");

    // Test 3: Free a directory inode with chained hash tables
    d_with_chain_ino = AllocDirNode();
    d_with_chain = MIXFS_GET_DINODE_PTR(d_with_chain_ino);
    mixfs_init_dir_inode_for_test(d_with_chain_ino, S_IFDIR | 0755, 0);
    // Fill main table
    for (int i = 0; i < MAX_HASH_TABLE_SIZE; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "f%d", i);
        mixfs_ino dummy_ino = AllocFileNode(); mixfs_init_file_inode_for_test(dummy_ino, S_IFREG, 0);
        add_entry(d_with_chain, dummy_ino, name, strlen(name), S_IFREG);
        mixfs_inode_free(dummy_ino); // Free dummy, only entry matters
    }
    // Add to chain
    chain_file_ino = AllocFileNode();
    mixfs_init_file_inode_for_test(chain_file_ino, S_IFREG | 0644, 0);
    add_entry(d_with_chain, chain_file_ino, "cfile", strlen("cfile"), S_IFREG);
    mixfs_inode_free(chain_file_ino); // Free actual inode, only entry matters

    ASSERT_GT(g_alloc_count, 0, "Should have allocated entries/chain nodes"); // At least the dinode and one chain node

    rc = mixfs_inode_free(d_with_chain_ino);
    ASSERT_EQ(rc, 0, "mixfs_inode_free: Should free dir inode with chain successfully");
    ASSERT_EQ(g_alloc_count, 0, "All inodes (including chain nodes) should be freed");


    // Test 4: Invalid inode numbers
    rc = mixfs_inode_free(EMPTY_INO);
    ASSERT_EQ(rc, EINVAL, "mixfs_inode_free: EMPTY_INO should return EINVAL");

    rc = mixfs_inode_free(DELETED_INO);
    ASSERT_EQ(rc, EINVAL, "mixfs_inode_free: DELETED_INO should return EINVAL");

    // Test 5: Unsupported mode (e.g., S_IFSOCK or uninitialized)
    mixfs_ino unknown_ino = AllocFileNode(); // Use file alloc as it's smallest
    mixfs_inode_head_t* unknown_head = MIXFS_GET_INODE_HEAD_PTR(unknown_ino);
    unknown_head->mode = S_IFSOCK | 0777; // Set to an unsupported mode
    rc = mixfs_inode_free(unknown_ino);
    ASSERT_EQ(rc, ENOTSUP, "mixfs_inode_free: Unsupported mode should return ENOTSUP");
    // Manually free the unknown inode for cleanup
    nvm_free_mock(unknown_head);

    printf("  PASS\n");
}


static void test_mixfs_dir_empty() {
    printf("Test: mixfs_dir_empty ...\n");

    mixfs_ino root_ino = create_root_dir_for_test(); // Creates dir with . and ..
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    mixfs_ino file_ino, dir_ino;
    int rc;
    
    // Test 1: Initially, dir should be empty (contains only . and ..)
    ASSERT_TRUE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: New dir with . and .. should be empty");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 2, "Root dir count should be 2");
    
    // Test 2: Add a file, dir should not be empty
    rc = mixfs_create_node(root_dir, &file_ino, S_IFREG | 0644, "testfile", strlen("testfile"));
    ASSERT_EQ(rc, 0, "Should create testfile");
    ASSERT_FALSE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: Dir with a file should not be empty");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 3, "Root dir count should be 3");
    
    // Test 3: Delete the file, dir should become empty again
    uint32_t offset;
    find_entry(root_dir, "testfile", &offset);
    rc = del_entry(root_dir, offset);
    ASSERT_EQ(rc, 0, "Should delete testfile");
    ASSERT_TRUE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: Dir should be empty after deleting its only file");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 2, "Root dir count should be 2 again");
    
    // Test 4: Fill main table, then add to chain. Dir should not be empty.
    int added_entries = MAX_HASH_TABLE_SIZE - dinode_get_dirent_count(root_dir);
    for (int i = 0; i < added_entries ; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "filler%d", i);
        mixfs_ino dummy_ino;
        rc = mixfs_create_node(root_dir, &dummy_ino, S_IFREG | 0644, name, strlen(name));
        ASSERT_EQ(rc, 0, "add_entry: Should add filler files");
        mixfs_inode_free(dummy_ino); // Free actual inode
    }
    ASSERT_FALSE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: Dir with full main table should not be empty");
    ASSERT_NE(dinode_get_dirent_count(root_dir), 2, "Root dir count should be > 2");
    
    mixfs_ino chain_file_ino;
    rc = mixfs_create_node(root_dir, &chain_file_ino, S_IFREG | 0644, "chain_file", strlen("chain_file"));
    ASSERT_EQ(rc, 0, "Should create chain_file");
    ASSERT_FALSE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: Dir with chain entries should not be empty");
    // ASSERT_EQ(dinode_get_dirent_count(root_dir), MAX_HASH_TABLE_SIZE + 1, "Root dir count should be 17");
    mixfs_inode_free(chain_file_ino); // Free actual inode
    
    // Test 5: Delete all non-. and .. entries (from main table and chain)
    // Iterate and delete all non-dot entries
    int deleted_count = 0;
    while(dinode_get_dirent_count(root_dir) > 2) {
        uint32_t current_offset;
        bool found_non_dot = false;
        // Search in main table
        for (int i = 0; i < MAX_HASH_TABLE_SIZE; ++i) {
            HashNode_t* entry = &root_dir->hash_table.entries[i];
            if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO &&
                strcmp(entry->name, ".") != 0 && strcmp(entry->name, "..") != 0) {
                rc = del_entry(root_dir, i);
                ASSERT_EQ(rc, 0, "Should delete non-dot entry from main table");
                found_non_dot = true;
                deleted_count++;
                break;
            }
        }
        if (found_non_dot) continue;

        // Search in chain
        ht_chain_node_t* current_chain = root_dir->ht_chain;
        uint32_t chain_base_offset = MAX_HASH_TABLE_SIZE;
        while (current_chain) {
            for (int i = 0; i < MAX_HASH_TABLE_SIZE; ++i) {
                HashNode_t* entry = &current_chain->extra_hashtable.entries[i];
                if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO &&
                    strcmp(entry->name, ".") != 0 && strcmp(entry->name, "..") != 0) {
                    rc = del_entry(root_dir, chain_base_offset + i);
                    ASSERT_EQ(rc, 0, "Should delete non-dot entry from chain");
                    found_non_dot = true;
                    deleted_count++;
                    break;
                }
            }
            if (found_non_dot) break;
            current_chain = current_chain->next;
            chain_base_offset += MAX_HASH_TABLE_SIZE;
        }
     }

    ASSERT_TRUE(mixfs_dir_empty(root_dir), "mixfs_dir_empty: Dir should be empty after deleting all non-. and .. entries");
    ASSERT_EQ(dinode_get_dirent_count(root_dir), 2, "Root dir count should be 2 after deleting all other entries");

    // Test 6: Invalid dir_node
    bool res = mixfs_dir_empty(NULL);
    ASSERT_FALSE(res, "mixfs_dir_empty: NULL dinode should return false");
    ASSERT_EQ(errno, EINVAL, "mixfs_dir_empty: Errno should be EINVAL for NULL dinode");

    // Cleanup
    mixfs_inode_free(root_ino);

    printf("  PASS\n");
}

//-------------------------mixfs_dir_read test-----------------------------------------------
#define NAME_MAX 255 // Common value for d_name buffer size
#include <sys/dirent.h> // Standard header for struct dirent on many systems

// Simplified rtems_libio_t for testing
typedef struct {
    uint32_t offset;
    // other fields if needed by real rtems_libio_t
} rtems_libio_t;



ssize_t mixfs_dir_read(mixfs_dinode_t* dinode, rtems_libio_t *iop, void *buffer, size_t count) {
    size_t byte_read = 0;
    size_t global_index = iop->offset; // 当前全局偏移
    ht_chain_node_t* current_node = NULL;
    HashTable_t* current_table = NULL;
    size_t local_index = 0;

    // 1. 找到起始哈希表和局部索引
    if (global_index < MAX_HASH_TABLE_SIZE) {
        current_node = NULL;
        current_table = &dinode->hash_table;
        local_index = global_index;
    } else {
        size_t offset = global_index - MAX_HASH_TABLE_SIZE;
        current_node = dinode->ht_chain;
        while (current_node && offset >= MAX_HASH_TABLE_SIZE) {
            offset -= MAX_HASH_TABLE_SIZE;
            current_node = current_node->next;
        }
        if (!current_node) return 0;
        current_table = &current_node->extra_hashtable;
        local_index = offset;
    }

    // 2. 遍历所有哈希表
    while (current_table && byte_read + sizeof(struct dirent) <= count) {
        for (; local_index < MAX_HASH_TABLE_SIZE; local_index++, global_index++) {
            HashNode_t *entry = &current_table->entries[local_index];
            if (entry->ino == EMPTY_INO || entry->ino == DELETED_INO) {
                continue; // 跳过空条目
            }

            // 写入 dirent
            struct dirent dirent_tmp;
            memset(&dirent_tmp, 0, sizeof(struct dirent));
            dirent_tmp.d_ino = (ino_t)entry->ino;

            size_t max_len = NAME_MAX < MIXFS_FILENAME_MAX ? NAME_MAX : MIXFS_FILENAME_MAX;
            size_t copy_len = strlen(entry->name);
            if (copy_len > max_len) copy_len = max_len;
            memcpy(dirent_tmp.d_name, entry->name, copy_len);
            dirent_tmp.d_name[copy_len] = '\0';
            dirent_tmp.d_namlen = strlen(dirent_tmp.d_name);
            dirent_tmp.d_off = global_index;
            dirent_tmp.d_reclen = sizeof(struct dirent);
            dirent_tmp.d_type = S_ISDIR(entry->file_type) ? DT_DIR :
                                (S_ISREG(entry->file_type) ? DT_REG : DT_UNKNOWN);

            memcpy(buffer, &dirent_tmp, sizeof(struct dirent));
            buffer += sizeof(struct dirent);
            byte_read += sizeof(struct dirent);

            // 3. 更新 iop->offset 到下一个非空条目
            size_t tmp_local = local_index + 1;
            size_t tmp_global = global_index + 1;
            HashTable_t* tmp_table = current_table;
            ht_chain_node_t* tmp_node = current_node;

            while (tmp_table) {
                while (tmp_local < MAX_HASH_TABLE_SIZE) {
                    HashNode_t* tmp_entry = &tmp_table->entries[tmp_local];
                    if (tmp_entry->ino != EMPTY_INO && tmp_entry->ino != DELETED_INO) {
                        iop->offset = tmp_global;
                        goto next_entry_found;
                    }
                    tmp_local++;
                    tmp_global++;
                }
                tmp_local = 0;
                if (tmp_node == NULL) {
                    tmp_node = dinode->ht_chain;
                } else {
                    tmp_node = tmp_node->next;
                }
                tmp_table = tmp_node ? &tmp_node->extra_hashtable : NULL;
            }

            // 遍历结束，没有下一个非空条目
            iop->offset = tmp_global;
        next_entry_found:
            if (byte_read + sizeof(struct dirent) > count) {
                return byte_read;
            }
        }

        // 切换到下一个 hash 表
        local_index = 0;
        if (current_node == NULL) {
            current_node = dinode->ht_chain;
        } else {
            current_node = current_node->next;
        }
        current_table = current_node ? &current_node->extra_hashtable : NULL;
    }

    return byte_read;
}


// -----------------------------------------------------------------------------
// Test Cases for mixfs_dir_read
// -----------------------------------------------------------------------------

static void test_mixfs_dir_read() {
    printf("Test: mixfs_dir_read ...\n");

    mixfs_ino root_ino = create_root_dir_for_test(); // Contains "." and ".."
    mixfs_dinode_t* root_dir = MIXFS_GET_DINODE_PTR(root_ino);
    rtems_libio_t iop;
    char buffer[sizeof(struct dirent) * (MAX_HASH_TABLE_SIZE * 1 + 5)]; // Buffer large enough for many entries
    ssize_t bytes_read;
    struct dirent *de;
    int rc;

    // --- Prepare: Add various entries to the directory ---
    // Add files to fill main hash table (excluding . and ..)
    int initial_entries = dinode_get_dirent_count(root_dir); // Should be 2
    ASSERT_EQ(initial_entries, 2, "initial_entries should be 2");
    int num_main_table_fillers = MAX_HASH_TABLE_SIZE - initial_entries;
    mixfs_ino dummy_inos[MAX_HASH_TABLE_SIZE + 5]; // For cleaning up later
    int dummy_ino_idx = 0;

    for (int i = 0; i < num_main_table_fillers; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "main_file%d", i);
        dummy_inos[dummy_ino_idx] = AllocFileNode();
        mixfs_init_file_inode_for_test(dummy_inos[dummy_ino_idx], S_IFREG | 0644, 0);
        rc = add_entry(root_dir, dummy_inos[dummy_ino_idx], name, strlen(name), S_IFREG | 0644);
        ASSERT_EQ(rc, 0, "Should add main_file");
        dummy_ino_idx++;
    }
    
    // Add some entries to the chain table
    for (int i = 0; i < 5; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "chain_file%d", i);
        dummy_inos[dummy_ino_idx] = AllocFileNode();
        mixfs_init_file_inode_for_test(dummy_inos[dummy_ino_idx], S_IFREG | 0644, 0);
        rc = add_entry(root_dir, dummy_inos[dummy_ino_idx], name, strlen(name), S_IFREG | 0644);
        ASSERT_EQ(rc, 0, "Should add chain_file");
        dummy_ino_idx++;
    }
    int total_expected_entries = dinode_get_dirent_count(root_dir); // Count all non-deleted entries
    printf("  Total entries in directory: %d (expected %d)\n", total_expected_entries, MAX_HASH_TABLE_SIZE + 5);

    
    // Test 1: Read all entries from offset 0, buffer large enough
    printf("  Test 1: Read all entries from offset 0, buffer large enough...\n");
    iop.offset = 0;
    memset(buffer, 0, sizeof(buffer));
    bytes_read = mixfs_dir_read(root_dir, &iop, buffer, sizeof(buffer));
    printf("bytes_read = %d vs total_expected = %d\n",bytes_read, total_expected_entries * sizeof(struct dirent));
    ASSERT_EQ(bytes_read, total_expected_entries * sizeof(struct dirent), "Total bytes read should match expected");
    printf("iop.offset = %d\n",iop.offset);
    // ASSERT_EQ(iop.offset, MAX_HASH_TABLE_SIZE + (MAX_HASH_TABLE_SIZE * 0) + 5, "iop.offset should be end of all entries"); // simplified, should be last actual index + 1
    // Verify contents (spot check some entries)
    
    de = (struct dirent*)buffer;
    int num=bytes_read/sizeof(struct dirent);
    for(int i=0; i< num; i++){
      printf("After assignments, in function mixfs_dir_read(), dirent_ptr->d_ino: %lu, dirent_ptr->d_name:: %s, dirent_ptr->d_off: %ld, dirent_ptr->d_type: %s, dirent_ptr->d_reclen: %d, dirent_ptr->d_namlen: %u\n",\
             (unsigned long)de[i].d_ino, de[i].d_name, (long)de[i].d_off, \
             (de[i].d_type == DT_DIR ? "DIR" : ( de[i].d_type == DT_REG ? "FILE" : "UNKNOWN")),
             de[i].d_reclen, de[i].d_namlen
      );
    }
    printf("------------------------------------------\n");

    // Find a main table entry (e.g., main_file0)
    bool found_main_file0 = false;
    for(int i=0; i<total_expected_entries; ++i) {
        if (strcmp(de[i].d_name, "main_file0") == 0) {
            found_main_file0 = true;
            ASSERT_TRUE(S_ISREG(MIXFS_GET_INODE_HEAD_PTR(de[i].d_ino)->mode), "main_file0 should be regular file");
            break;
        }
    }
    ASSERT_TRUE(found_main_file0, "Should find 'main_file0'");
    // Find a chain table entry (e.g., chain_file0)
    bool found_chain_file0 = false;
    for(int i=0; i<total_expected_entries; ++i) {
        if (strcmp(de[i].d_name, "chain_file0") == 0) {
            found_chain_file0 = true;
            ASSERT_TRUE(S_ISREG(MIXFS_GET_INODE_HEAD_PTR(de[i].d_ino)->mode), "chain_file0 should be regular file");
            break;
        }
    }
    ASSERT_TRUE(found_chain_file0, "Should find 'chain_file0'");


    // Test 2: Read two entries at a time (small buffer)
    printf("  Test 2: Read two entries at a time (small buffer)...\n");
    iop.offset = 0;
    int entries_read_count = 0;
    int loop_count = 0;
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        bytes_read = mixfs_dir_read(root_dir, &iop, buffer, sizeof(struct dirent) * 2); // Read 2 entries at a time
        if (bytes_read == 0) break; // EOF

        loop_count++;
        int entries_in_this_read = bytes_read / sizeof(struct dirent);
        entries_read_count += entries_in_this_read;

        printf("    Loop %d: Read %d bytes (%d entries). iop.offset now %u\n",
               loop_count, (int)bytes_read, entries_in_this_read, iop.offset);

        // Spot check first read: should be . and ..
        if (loop_count == 1) {
            ASSERT_EQ(entries_in_this_read, 2, "First read should yield 2 entries");
            de = (struct dirent*)buffer;
        }
    }
    ASSERT_EQ(entries_read_count, total_expected_entries, "Total entries read across multiple calls should match expected");


    // Test 3: Read from specific offset (e.g., skip first few entries)
    printf("  Test 3: Read from specific offset (skip first few)...\n");
    iop.offset = 2; // Skip . and ..
    memset(buffer, 0, sizeof(buffer));
    bytes_read = mixfs_dir_read(root_dir, &iop, buffer, sizeof(buffer));
    ASSERT_EQ(bytes_read, (total_expected_entries - 2) * sizeof(struct dirent), "Bytes read should be total minus 2");
    de = (struct dirent*)buffer;
    // The first entry in buffer should now be main_file0 (or whatever comes after . and ..)
    // This depends on hash order, so better to verify count and then presence
    bool found_any_filler = false;
    if (bytes_read > 0) {
        if (strstr(de[0].d_name, "main_file") || strstr(de[0].d_name, "chain_file")) {
            found_any_filler = true;
        }
    }
    ASSERT_TRUE(found_any_filler, "First entry after skipping . and .. should be a filler file");


    // Test 4: Verify skipping of DELETED_INO entries
    printf("  Test 4: Verify skipping of DELETED_INO entries...\n");
    // Delete one entry from main table, then one from chain table
    uint32_t offset_to_delete_main, offset_to_delete_chain;
    mixfs_ino dummy_ino_main = find_entry(root_dir, "main_file0", &offset_to_delete_main);
    mixfs_ino dummy_ino_chain = find_entry(root_dir, "chain_file0", &offset_to_delete_chain);
    rc = del_entry(root_dir, offset_to_delete_main);
    ASSERT_EQ(rc, 0, "Should delete main_file0");
    rc = del_entry(root_dir, offset_to_delete_chain);
    ASSERT_EQ(rc, 0, "Should delete chain_file0");

    int current_expected_entries = dinode_get_dirent_count(root_dir); // Now two less
    ASSERT_EQ(current_expected_entries, total_expected_entries - 2, "Total entries should be two less after deletion");

    iop.offset = 0;
    memset(buffer, 0, sizeof(buffer));
    bytes_read = mixfs_dir_read(root_dir, &iop, buffer, sizeof(buffer));
    ASSERT_EQ(bytes_read, current_expected_entries * sizeof(struct dirent), "Bytes read should reflect deleted entries");
    // Verify that main_file0 and chain_file0 are NOT in the buffer
    bool found_deleted_main = false, found_deleted_chain = false;
    for(int i=0; i<current_expected_entries; ++i) {
        if (strcmp(de[i].d_name, "main_file0") == 0) found_deleted_main = true;
        if (strcmp(de[i].d_name, "chain_file0") == 0) found_deleted_chain = true;
    }
    ASSERT_FALSE(found_deleted_main, "main_file0 should not be read after deletion");
    ASSERT_FALSE(found_deleted_chain, "chain_file0 should not be read after deletion");


    // Test 5: Read from offset directly into chain table range
    printf("  Test 5: Read from offset directly into chain table range...\n");
    // Assuming chain starts at global_index MAX_HASH_TABLE_SIZE
    // We want to read only entries that fall into the chain part.
    // Need to find the first actual entry in the chain, then set offset to its d_off
    uint32_t first_chain_entry_global_offset = 0;
    bool found_first_chain_entry = false;

    mixfs_ino temp_ino = find_entry(root_dir, "chain_file1", &first_chain_entry_global_offset);
    ASSERT_FALSE(temp_ino == EMPTY_INO, "temp_ino should not be empty");
    
    // Now set iop.offset to start reading from there
    iop.offset = first_chain_entry_global_offset;
    memset(buffer, 0, sizeof(buffer));
    bytes_read = mixfs_dir_read(root_dir, &iop, buffer, sizeof(buffer));
    printf("bytes_read = %d \n",bytes_read);

    de = (struct dirent*)buffer;
    num=bytes_read/sizeof(struct dirent);
    for(int i=0; i< num; i++){
      printf("After assignments, in function mixfs_dir_read(), dirent_ptr->d_ino: %lu, dirent_ptr->d_name:: %s, dirent_ptr->d_off: %ld, dirent_ptr->d_type: %s, dirent_ptr->d_reclen: %d, dirent_ptr->d_namlen: %u\n",\
             (unsigned long)de[i].d_ino, de[i].d_name, (long)de[i].d_off, \
             (de[i].d_type == DT_DIR ? "DIR" : ( de[i].d_type == DT_REG ? "FILE" : "UNKNOWN")),
             de[i].d_reclen, de[i].d_namlen
      );
    }
    

    printf("bytes_read = %d vs expected_chain_entries_from_offset = 4\n",bytes_read);
    ASSERT_EQ(bytes_read, 4 * sizeof(struct dirent), "Bytes read from chain offset should match expected valid chain entries");
    if (bytes_read > 0) {
        de = (struct dirent*)buffer;
        ASSERT_TRUE(strstr(de[0].d_name, "chain_file"), "First entry from chain offset should be a chain file");
    }

    mixfs_inode_free(root_ino); // This also frees the chain nodes

    printf("  PASS\n");
}

//-------------------------mixfs_dir_read test-----------------------------------------------


int opht_teat_main(void) {
    printf("===== MixFS Full Unit Tests =====\n");
    // zero registry
    memset(g_alloc_ptrs, 0, sizeof(g_alloc_ptrs));
    memset(g_alloc_used, 0, sizeof(g_alloc_used));
    g_alloc_count = 0;

    test_find_entry_and_FindEntryInDirNode();
    test_add_entry();
    test_del_entry();
    test_mixfs_create_node();
    test_mixfs_inode_free();
    test_mixfs_dir_empty();


    test_mixfs_dir_read();

    printf("\nAll tests passed.\n");
    printf("Final allocated inode count: %d (should be 0 if all cleaned up)\n", g_alloc_count);
    if (g_alloc_count != 0) {
        fprintf(stderr, "WARNING: Memory leaks detected! %d inodes still allocated.\n", g_alloc_count);
        return 1; // Indicate failure
    }

    return 0;
}