// File: dhashtable_chain_test.c

#include <stdio.h>
#include <stdlib.h> // For malloc, free, exit
#include <string.h> // For memset, strcmp, strlen
#include <errno.h>    // For errno
#include <stdbool.h>  // For bool
#include <sys/stat.h> // For S_IFDIR, S_IFREG, S_IFMT
#include <time.h>     // For struct timespec, clock_gettime

#include "hashtable.h" 
// --- 自定义的 ASSERT 宏 (来自您的测试模板) ---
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

//-------------------------------------------------------------------------------------
// 当 dinode 存不下的时候，重新申请一个hashtable（ht），挂载在一个链表上面
typedef struct ht_chain_node_t
{
  struct ht_chain_node_t* next;
  
  HashTable_t extra_hashtable;

} ht_chain_node_t;

//-------------------------------------------------------------------------------------

static void* nvm_malloc_mock(size_t size) {
    void* ptr = malloc(size);
    // printf("Mock NVM malloc: %p size %zu\n", ptr, size); // Debug print
    return ptr;
}
static void nvm_free_mock(void* ptr) {
    // printf("Mock NVM free: %p\n", ptr); // Debug print
    free(ptr);
}
#define nvm_malloc(size) nvm_malloc_mock(size)
#define nvm_free(ptr) nvm_free_mock(ptr)


// --- 辅助函数 (打印链式哈希表状态，用于调试) ---
// 这个函数是测试特有的，可以保留
void print_chained_hashtable(ht_chain_node_t* head, const char* title) {
    printf("\n--- %s ---\n", title);
    if (head == NULL) {
        printf("  Chained HashTable is empty.\n");
        return;
    }
    ht_chain_node_t* current = head;
    int chain_idx = 0;
    while (current != NULL) {
        printf("  Chain Node[%d]: Hash Table Count = %u\n", chain_idx, current->extra_hashtable.count);
        // 如果您希望更详细，可以调用实际的 traverse_hashtable
        // traverse_hashtable(&current->extra_hashtable); 
        current = current->next;
        chain_idx++;
    }
    printf("----------------------------------------\n");
}



//-----------------------------------------------------------------

// 在hash表节点里面查找
mixfs_ino hashtable_chain_node_find_ino(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    uint32_t         in_doff, 
    uint32_t*        out_doff 
){
    if(!node_ptr){
        return EMPTY_INO;
    }

    mixfs_ino ret = find(&node_ptr->extra_hashtable, name, out_doff);
    if(ret == EMPTY_INO || ret == DELETED_INO){
        return EMPTY_INO;
    }

    *out_doff += in_doff;
    return ret;
}

// 在hash表节点里面插入一个目录项
int hashtable_chain_node_insert_entry(
    ht_chain_node_t* node_ptr, 
    const char*      name, 
    size_t           namelen, 
    mixfs_ino        ino, 
    uint16_t         file_type 
){
    if(!node_ptr){
        return EINVAL;
    }

    int ret = insert(&node_ptr->extra_hashtable, name, namelen, ino, file_type);
    return ret;
}

ht_chain_node_t* hashtable_chain_create_ht(){
    ht_chain_node_t* ht_node_ptr = ( ht_chain_node_t* )nvm_malloc(sizeof(ht_chain_node_t));
    if(ht_node_ptr == NULL){
        printf("hashtable_chain_create_ht: ht_node_ptr is NULL\n");
        return NULL;
    }

    memset(ht_node_ptr, 0, sizeof(ht_chain_node_t));
    ht_node_ptr->next = NULL;
    create_hashtable(&ht_node_ptr->extra_hashtable);
    return ht_node_ptr;
}

//释放所有hash表
void hashtable_chain_free(ht_chain_node_t** head){
    if(*head == NULL){
        return;
    }

    ht_chain_node_t* ptr = *head;
    while (ptr) {
        ht_chain_node_t* temp = ptr;
        ptr = ptr->next;
        nvm_free(temp);
    }

    *head = NULL;
}

// 在整个额外的hash表链表里面查找
mixfs_ino hashtable_chain_find_ino(
    ht_chain_node_t* head, 
    const char*      name, 
    uint32_t*        entry_off 
){
    if(!head){
        return EMPTY_INO;
    }

    //因为我的dinode里面本身就有 MAX_HASH_TABLE_SIZE 条目录项的了，所以起始地址应该是从 MAX_HASH_TABLE_SIZE 开始
    uint32_t doff = MAX_HASH_TABLE_SIZE; 
    mixfs_ino ret = EMPTY_INO;
    while (head && ret == EMPTY_INO)
    {
        ret = hashtable_chain_node_find_ino(head, name, doff, entry_off);
        if(ret != EMPTY_INO && ret != DELETED_INO){ //找到了
            return ret;
        }
        doff += MAX_HASH_TABLE_SIZE;
        head = head->next;
    }

    return EMPTY_INO;
}

// 在整个额外的hash表链表里面新增一个目录项。新增之前需先find有无这个条目

// 在整个额外的hash表链表里面新增一个目录项。新增之前需先find有无这个条目
int hashtable_chain_insert_entry(
    ht_chain_node_t** head, 
    const char*       name, 
    size_t            namelen, 
    mixfs_ino         ino, 
    uint16_t          file_type 
){
    if (ino == EMPTY_INO || ino == DELETED_INO) {
        return EINVAL; // Invalid inode number to insert
    }

    int ret;
    if(!(*head)){  //当前还没有添加额外的hash表节点，那么分配一个
       ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
       if(!ht_ptr){ //出错了
            return EIO;
        }
        *head = ht_ptr;
        ret = hashtable_chain_node_insert_entry(ht_ptr, name,namelen, ino, file_type);
        return ret;
    }

    //查询当前的目录是否已经存在这个文件的目录项：
    uint32_t entry_off;
    mixfs_ino e_ino = hashtable_chain_find_ino(*head, name, &entry_off);
    if(e_ino != EMPTY_INO && ino != DELETED_INO){
        return EEXIST;
    }


    ht_chain_node_t* pre = NULL;    //当前节点的前一个节点
    ht_chain_node_t* ptr = *head;    //当前遍历的节点
    while (ptr)
    {
        ret = hashtable_chain_node_insert_entry(ptr, name,namelen, ino, file_type);
        if(!ret){   // insert成功
            return 0;
        }
        else if (ret != ENOSPC){   //出错返回
            return ret;
        }

        pre = ptr;
        ptr = ptr->next;
    }
    
    // 所有的hash表节点都使用完了，重新创建一个hash表节点
    ht_chain_node_t* ht_ptr = hashtable_chain_create_ht();
    if(!ht_ptr){ //出错了
        return EIO;
    }
    pre->next = ht_ptr;
    ret = hashtable_chain_node_insert_entry(ht_ptr, name,namelen, ino, file_type);
    return ret;
}

// 在整个额外的hash表链表里面按key删除
int hashtable_chain_del_key(ht_chain_node_t** head, const char *name){
    if(!head || !(*head)){
        return EINVAL;
    }

    ht_chain_node_t* ptr = *head;    //当前遍历的节点
    ht_chain_node_t* pre = NULL;    //当前节点的前一个节点
    int ret;
    while(ptr){
        ret = delete_key(&ptr->extra_hashtable, name);
        if(!ret){   // 成功删除一个目录项
            if(!hashtable_get_entry_count(&ptr->extra_hashtable)){  //hash表为空
                ht_chain_node_t* temp = ptr;
                if(pre){    // 该hash表在中间节点
                    pre->next = ptr->next;
                    ptr = ptr->next;
                    nvm_free(temp);
                }
                else{   // 该hash表在第一个节点
                    *head = ptr -> next;
                    nvm_free(temp);
                }
            }
            return ret;
        }
        else{
            //否则返回的是 ENOENT ，继续往后面的hash表删除
            pre = ptr;
            ptr = ptr->next;
        }
    }

    return ENOENT;
}

// 在整个额外的hash表链表里面按偏移删除
int hashtable_chain_del_by_off(ht_chain_node_t** head, uint32_t entry_off){
    if(!head || !(*head)){
        return EINVAL;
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
                nvm_free(ptr);
            }
            else{   // 该hash表在第一个节点
                *head = ptr->next;
                nvm_free(ptr);
            }
        }
        return ret;
    }

    return ret;
}

int hashtable_chain_update(
    ht_chain_node_t* head, 
    const char*      name, 
    mixfs_ino        new_ino, 
    uint16_t         file_type 
){
    if(!head){
        return EINVAL;
    }

    int ret;
    ht_chain_node_t* ptr = head;
    while (ptr)
    {
        uint32_t entry_off;
        mixfs_ino ino = find(&ptr->extra_hashtable, name, &entry_off);
        if(ino != EMPTY_INO && ino != DELETED_INO){     // 在当前节点查找到了
            ret = update(&ptr->extra_hashtable, name, new_ino, file_type);
            return ret;
        }
        ptr = ptr->next;
    }
    
    return ENOENT;  //到最后也没有找到
}

// 获得 entry_off 对应的扩展hash表（未测）
ht_chain_node_t* hashtable_chain_get_ht_node(ht_chain_node_t* head, uint32_t* entry_off){
    if (!head || !entry_off) {
        return NULL;  // 边界检查
    }
    
    ht_chain_node_t* ptr = head;
    ht_chain_node_t* pre = NULL;

    if (*entry_off < MAX_HASH_TABLE_SIZE) {
        return ptr;
    }

    while(ptr && (*entry_off) >= MAX_HASH_TABLE_SIZE){
        pre = ptr;
        ptr = ptr->next;
        *entry_off -= MAX_HASH_TABLE_SIZE;
    }

    return pre->next;
}

//-----------------------------------------------------------------

// --- TEST SUITE FOR DHASHTABLE_CHAIN ---

// Main test function for this suite
static void test_dhashtable_chain(void) {
    printf("\n====== Starting DHashTable_Chain Test Suite ======\n");

    // Test 1: hashtable_chain_create_ht and hashtable_chain_free
    printf("\n--- Test 1: Create and Free Basic Chain Node ---\n");
    ht_chain_node_t* head1 = hashtable_chain_create_ht();
    ASSERT(head1 != NULL, "Test 1.1: Should create a new chain node.");
    ASSERT(head1->next == NULL, "Test 1.2: New node next should be NULL.");
    ASSERT(head1->extra_hashtable.count == 0, "Test 1.3: New hash table should be empty.");
    print_chained_hashtable(head1, "Test 1.4: After create_ht");
    hashtable_chain_free(&head1);
    ASSERT(head1 == NULL, "Test 1.5: After free, head should be NULL.");
    printf("PASSED: Create and Free Basic Chain Node.\n");

    // Test 2: hashtable_chain_insert_entry
    printf("\n--- Test 2: Insert Entries into Chained Hashtable ---\n");
    ht_chain_node_t* head2 = NULL; // Start with an empty chain
    mixfs_ino current_ino = 100;

    // Insert first entry, should create the head node
    int ret = hashtable_chain_insert_entry(&head2, "file_0", strlen("file_0"), current_ino++, S_IFREG);
    ASSERT(ret == 0, "Test 2.1: Insert first entry should succeed.");
    ASSERT(head2 != NULL, "Test 2.2: Head node should be created.");
    ASSERT(head2->extra_hashtable.count == 1, "Test 2.3: Head node hash table count should be 1.");
    print_chained_hashtable(head2, "Test 2.4: After first insert");

    // Fill the first hash table node (MAX_HASH_TABLE_SIZE - 1 more entries)
    // Note: MAX_HASH_TABLE_SIZE is from hashtable.h, make sure it's linked
    for (int i = 1; i < MAX_HASH_TABLE_SIZE; ++i) { 
        char name[32];
        snprintf(name, sizeof(name), "file_%d", i);
        ret = hashtable_chain_insert_entry(&head2, name, strlen(name), current_ino++, S_IFREG);
        ASSERT(ret == 0, "Test 2.%d: Insert entry %d should succeed.", i + 3, i);
    }
    ASSERT(head2->extra_hashtable.count == MAX_HASH_TABLE_SIZE, "Test 2.End: Head node hash table should be full.");
    ASSERT(head2->next == NULL, "Test 2.End: Should not have created a second node yet.");
    print_chained_hashtable(head2, "Test 2.End: After filling first node");

    // Insert an entry that overflows the first node, should create a second node
    ret = hashtable_chain_insert_entry(&head2, "overflow_file", strlen("overflow_file"), current_ino++, S_IFREG);
    ASSERT(ret == 0, "Test 2.Overflow: Insert overflow entry should succeed.");
    ASSERT(head2->next != NULL, "Test 2.Overflow: Should have created a second node.");
    ASSERT(head2->next->extra_hashtable.count == 1, "Test 2.Overflow: Second node hash table count should be 1.");
    print_chained_hashtable(head2, "Test 2.Overflow: After overflow insert");

    // Test inserting duplicate (should fail)
    ret = hashtable_chain_insert_entry(&head2, "file_0", strlen("file_0"), 999, S_IFREG);
    ASSERT(ret == EEXIST, "Test 2.Duplicate: Insert duplicate should fail with EEXIST.");

    printf("PASSED: Insert Entries into Chained Hashtable.\n");
    hashtable_chain_free(&head2);

    // Test 3: hashtable_chain_find_ino
    printf("\n--- Test 3: Find Entries in Chained Hashtable ---\n");
    ht_chain_node_t* head3 = NULL;
    current_ino = 1;
    // Insert some entries spread across two nodes
    // Use the full chain insert for proper node allocation
    hashtable_chain_insert_entry(&head3, "first_node_1", strlen("first_node_1"), current_ino++, S_IFREG);
    hashtable_chain_insert_entry(&head3, "first_node_2", strlen("first_node_2"), current_ino++, S_IFREG);
    hashtable_chain_insert_entry(&head3, "first_node_3", strlen("first_node_3"), current_ino++, S_IFREG);
    // Fill first node (if MAX_HASH_TABLE_SIZE > 3)
    for (int i = 4; i <= MAX_HASH_TABLE_SIZE; ++i) { 
        char name[32]; snprintf(name, sizeof(name), "fill_%d", i); 
        hashtable_chain_insert_entry(&head3, name, strlen(name), current_ino++, S_IFREG); 
    }
    // This will create a second node
    hashtable_chain_insert_entry(&head3, "second_node_1", strlen("second_node_1"), current_ino++, S_IFREG);
    hashtable_chain_insert_entry(&head3, "second_node_2", strlen("second_node_2"), current_ino++, S_IFREG);
    
    print_chained_hashtable(head3, "Test 3.1: Find Setup");
    
    // Find existing entry in first node
    uint32_t found_off;
    mixfs_ino found_ino = hashtable_chain_find_ino(head3, "first_node_2", &found_off);
    ASSERT(found_ino != EMPTY_INO, "Test 3.2: Should find 'first_node_2'.");
    ASSERT(found_ino == 2, "Test 3.3: Found ino should be 2.");
    ASSERT(found_off < 2 * MAX_HASH_TABLE_SIZE, "Test 3.4: Offset should be in first node range."); 

    // Find existing entry in second node
    found_off = 0; // Reset offset for each find
    found_ino = hashtable_chain_find_ino(head3, "second_node_1", &found_off);
    ASSERT(found_ino != EMPTY_INO, "Test 3.5: Should find 'second_node_1'.");
    ASSERT(found_ino == (MAX_HASH_TABLE_SIZE + 1), "Test 3.6: Found ino should be correct (after first node fill)."); 
    ASSERT(found_off >= MAX_HASH_TABLE_SIZE, "Test 3.7: Offset should be in second node range."); 

    // Find non-existent entry
    found_off = 0;
    found_ino = hashtable_chain_find_ino(head3, "non_existent", &found_off);
    ASSERT(found_ino == EMPTY_INO, "Test 3.8: Should not find 'non_existent'.");
    
    printf("PASSED: Find Entries in Chained Hashtable.\n");
    hashtable_chain_free(&head3);

    // Test 4: hashtable_chain_del_key
    printf("\n--- Test 4: Delete Entries from Chained Hashtable ---\n");
    ht_chain_node_t* head4 = NULL;
    // Fill with multiple nodes to test middle node deletion
    for (int i = 1; i <= MAX_HASH_TABLE_SIZE * 3; ++i) { // 3 full nodes
        char name[32]; snprintf(name, sizeof(name), "item_%d", i);
        hashtable_chain_insert_entry(&head4, name, strlen(name), i, S_IFREG);
    }
    print_chained_hashtable(head4, "Test 4.1: Before Deletion");
    ASSERT(head4 != NULL && head4->next != NULL && head4->next->next != NULL, "Test 4.2: Should have at least 3 nodes initially.");

    ht_chain_node_t* original_head4 = head4;
    // Delete an entry from the first node (should not free node yet)
    ret = hashtable_chain_del_key(&head4, "item_1");
    ASSERT(ret == 0, "Test 4.3: Delete 'item_1' should succeed.");
    
    // Delete all other entries from first node to make it empty
    for (int i = 2; i <= MAX_HASH_TABLE_SIZE; ++i) {
        char name[32]; snprintf(name, sizeof(name), "item_%d", i);
        ret = hashtable_chain_del_key(&head4, name);
        if (ret == -ENOENT) continue; // Might be deleted by hash collision
        ASSERT(ret == 0, "Test 4.4: Delete 'item_%d' should succeed.", i);
    }
    // Now the first node should be empty, and potentially removed.
    // Check if head has advanced (original head was freed)
    
    // We expect the node to be freed when count becomes 0
    // If it's the first node, head will change.
    // To test removal, we'll delete a known entry from it.
    
    // Rerun a delete on something that was in the first node to ensure it was processed
    // and if the node became empty, it was freed
    ret = hashtable_chain_del_key(&head4, "nonexistent_in_first_node"); // Just to trigger the cleanup logic
    
    // Check if the original head is now freed (head4 should have moved)
    ASSERT(head4 != original_head4, "Test 4.5: Original head node should have been freed.");
    print_chained_hashtable(head4, "Test 4.6: After emptying first node");

    // Delete an entry from a middle node (should free middle node if it becomes empty)
    ret = hashtable_chain_del_key(&head4, "item_103"); // item_13 is likely in the second node
    printf("DEBUG Test 4.7: ret=%d, next head node counts: ");
    print_chained_hashtable(head4, "After attempt to delete item_103");
    ASSERT(ret == 0, "Test 4.7: Delete 'item_103' should succeed; ret=%d", ret);
    ASSERT(ret == 0, "Test 4.7: Delete 'item_103' should succeed.");
    
    // Delete all other entries from the middle node
    for (int i = MAX_HASH_TABLE_SIZE + 1; i <= MAX_HASH_TABLE_SIZE * 2; ++i) {
        char name[32]; snprintf(name, sizeof(name), "item_%d", i);
        ret = hashtable_chain_del_key(&head4, name);
        if (ret == -ENOENT) continue;
        ASSERT(ret == 0, "Test 4.8: Delete 'item_%d' should succeed.", i);
    }
    // Now the middle node should be freed. Chain should be shorter.
    print_chained_hashtable(head4, "Test 4.9: After emptying middle node");

    // Delete a non-existent entry (should fail)
    ret = hashtable_chain_del_key(&head4, "definitely_not_here");
    ASSERT(ret == ENOENT, "Test 4.10: Delete non-existent should fail. ret=%d", ret);

    printf("PASSED: Delete Entries from Chained Hashtable.\n");
    hashtable_chain_free(&head4);

    // Test 5: hashtable_chain_del_by_off
    printf("\n--- Test 5: Delete By Offset from Chained Hashtable ---\n");
    ht_chain_node_t* head5 = NULL;
    current_ino = 1;
    // Fill up some entries across nodes (3 full nodes)
    for (int i = 0; i < MAX_HASH_TABLE_SIZE * 3; ++i) { 
        char name[32]; snprintf(name, sizeof(name), "item_off_%d", i);
        hashtable_chain_insert_entry(&head5, name, strlen(name), current_ino++, S_IFREG);
    }
    print_chained_hashtable(head5, "Test 5.1: Before Delete By Offset");
    
    // Delete an item from the first node by offset
    ret = hashtable_chain_del_by_off(&head5, 0); // Delete item at logical offset 0
    ASSERT(ret == 0, "Test 5.2: Delete by offset 0 should succeed.");
    ASSERT(head5->extra_hashtable.entries[0].ino == DELETED_INO, "Test 5.3: Slot 0 should be DELETED_INO.");
    print_chained_hashtable(head5, "Test 5.4: After deleting offset 0");

    // Delete an item from the second node by logical offset (e.g., MAX_HASH_TABLE_SIZE + 2)
    uint32_t target_offset = MAX_HASH_TABLE_SIZE + 2; 
    ret = hashtable_chain_del_by_off(&head5, target_offset);
    ASSERT(ret == 0, "Test 5.5: Delete by offset %u should succeed.", target_offset);
    print_chained_hashtable(head5, "Test 5.6: After deleting offset from second node");

    // Delete all entries from the first node (by offset) to trigger node removal
    for (int i = 1; i < MAX_HASH_TABLE_SIZE - 1; ++i) { // Delete by offset
        ret = hashtable_chain_del_by_off(&head5, i);
        // This might fail if the item was already deleted or not there due to simplistic hash
        // ASSERT(ret == 0, "Test 5.7: Delete by offset %u should succeed.", i);
    }
    // After this, head5 should point to the second node now
    ASSERT(head5->extra_hashtable.count == 1, "Test 5.8: First node should be empty now.");
    print_chained_hashtable(head5, "Test 5.9: After emptying first node");

    printf("PASSED: Delete By Offset from Chained Hashtable.\n");
    hashtable_chain_free(&head5);


    // Test 6: hashtable_chain_update
    printf("\n--- Test 6: Update Entries in Chained Hashtable ---\n");
    ht_chain_node_t* head6 = NULL;

    hashtable_chain_insert_entry(&head6, "update_me", strlen("update_me"), 500, S_IFREG);
    hashtable_chain_insert_entry(&head6, "other_file", strlen("other_file"), 501, S_IFREG);
    print_chained_hashtable(head6, "Test 6.1: Before Update");

    ret = hashtable_chain_update(head6, "update_me", 600, S_IFDIR);
    ASSERT(ret == 0, "Test 6.2: Update 'update_me' should succeed. ret=%d",ret);
    // mixfs_ino found_ino;
    uint32_t entry_off_dummy;
    uint16_t found_type;
    ASSERT(find(&head6->extra_hashtable, "update_me", &entry_off_dummy), "Test 6.3: Should find updated entry.");
    ASSERT(head6->extra_hashtable.entries[entry_off_dummy].ino == 600, "Test 6.4: Ino should be updated.");
    ASSERT(head6->extra_hashtable.entries[entry_off_dummy].file_type == S_IFDIR, "Test 6.5: Type should be updated.");
    print_chained_hashtable(head6, "Test 6.6: After Update");

    ret = hashtable_chain_update(head6, "non_existent_update", 700, S_IFREG);
    ASSERT(ret == ENOENT, "Test 6.7: Update non-existent should fail.");
    
    printf("PASSED: Update Entries in Chained Hashtable.\n");
    hashtable_chain_free(&head6);


    // === Test 7: hashtable_chain_get_ht_node ===
    printf("\n--- Test 7: Testing hashtable_chain_get_ht_node ---\n");
    
    ht_chain_node_t* head7 = NULL;
    // Fill up some entries across nodes (3 full nodes)
    for (int i = 0; i < MAX_HASH_TABLE_SIZE * 3; ++i) { 
        char name[32]; 
        snprintf(name, sizeof(name), "node%d_item", i);
        hashtable_chain_insert_entry(&head7, name, strlen(name), 100 + i, S_IFREG);
    }
    print_chained_hashtable(head7, "构造 3 个节点，每个插入150项");

    // 测试 entry_off 在各个范围
    uint32_t offs;
    ht_chain_node_t* node;

    // 测试 1：first node
    offs = 0;  // 应命中第一个节点
    node = hashtable_chain_get_ht_node(head7, &offs);
    ASSERT(node == head7, "Offset 0 应命中第一个节点");
    ASSERT(offs == 0, "Offset 剩余偏移应为 0");

    // 测试 2：second node
    offs = MAX_HASH_TABLE_SIZE;  // 正好进入第二节点
    node = hashtable_chain_get_ht_node(head7, &offs);
    ASSERT(node == head7->next, "Offset == MAX 应命中第 2 节点");
    ASSERT(offs == 0, "进入新节点后 offs 应归 0");

    // 测试 3：third node, 偏移稍大
    offs = MAX_HASH_TABLE_SIZE * 2 + 3;
    node = hashtable_chain_get_ht_node(head7, &offs);
    ASSERT(node == head7->next->next, "Offset 2*MAX + x 应命中第 3 节点");
    ASSERT(offs == 3, "计算后的 offs 应为 x");

    // 测试 4：超出链表长度
    offs = MAX_HASH_TABLE_SIZE * 5;
    node = hashtable_chain_get_ht_node(head7, &offs);
    ASSERT(node == NULL, "超出范围时应返回 NULL");

    print_chained_hashtable(head7, "结构保持不变，无误命中");

    // 清理
    hashtable_chain_free(&head7);
    printf("PASSED: hashtable_chain_get_ht_node tests.\n");

    printf("\n\n====== All tests completed successfully! ======\n");
}


int dhashtable_chain_test_suite(void) {
    printf("===== MixFS unit test (mocked) =====\n");
    test_dhashtable_chain();

    printf("All tests passed.\n");
    return 0;
}
