#include <rtems.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdbool.h> 
#include <string.h>

#include "hashtable.h"
#include "mixfs_file_systerm.h"
#include "test_runner.h"

// Define some file types for testing (using common S_IF macros if available, or placeholders)
#ifndef S_IFREG
#define S_IFREG 0x8000 // Placeholder for a regular file type
#endif
#ifndef S_IFDIR
#define S_IFDIR _IFDIR // Use _IFDIR from your code, or S_IFDIR if available
#endif

#define TEST_FILE_TYPE_FILE  S_IFREG
#define TEST_FILE_TYPE_DIR   S_IFDIR

// Declare a global hash table for testing
static HashTable_t test_table;

// --- Test Cases ---

/**
 * @brief 测试 create_hashtable 函数。
 * 验证哈希表创建后计数为0，所有槽位都为空 (EMPTY_INO)。
 */
bool test_case_create_hashtable() {
    create_hashtable(&test_table);

    ASSERT_EQUAL(test_table.count, 0);
    for (int i = 0; i < MAX_HASH_TABLE_SIZE; ++i) {
        ASSERT_EQUAL(test_table.entries[i].ino, EMPTY_INO);
        ASSERT_TRUE(test_table.entries[i].name[0] == '\0'); // 确认文件名被清空
    }
    return true;
}

/**
 * @brief 测试 insert 函数的基本功能。
 * 插入文件和目录，验证 count 和 find 的结果。
 */
bool test_case_insert_basic() {
    create_hashtable(&test_table); // Start clean for each test case

    int result;
    mixfs_ino found_ino;
    uint32_t entry_off;

    // Test 1: Insert a regular file
    result = insert(&test_table, "file1.txt", strlen("file1.txt"), 100, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 1);

    found_ino = find(&test_table, "file1.txt", &entry_off);
    ASSERT_EQUAL(found_ino, 100);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_FILE);

    // Test 2: Insert a directory
    result = insert(&test_table, "mydir", strlen("mydir"), 200, TEST_FILE_TYPE_DIR);
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 2);

    found_ino = find(&test_table, "mydir", &entry_off);
    ASSERT_EQUAL(found_ino, 200);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_DIR);

    // Test 3: Insert with maximum filename length
    char long_name[MIXFS_FILENAME_MAX + 2]; // +1 for null, +1 for overflow check
    memset(long_name, 'a', MIXFS_FILENAME_MAX);
    long_name[MIXFS_FILENAME_MAX] = 'Z'; // Character at truncation point if it were MIXFS_FILENAME_MAX+1
    long_name[MIXFS_FILENAME_MAX + 1] = '\0'; // Ensure source string is null-terminated

    // The name actually inserted will be 'a' repeated MIXFS_FILENAME_MAX times
    char expected_name[MIXFS_FILENAME_MAX + 1];
    memset(expected_name, 'a', MIXFS_FILENAME_MAX);
    expected_name[MIXFS_FILENAME_MAX] = '\0';

    result = insert(&test_table, long_name, sizeof(long_name), 300, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 3);

    found_ino = find(&test_table, expected_name, &entry_off); // Search with the truncated name
    ASSERT_EQUAL(found_ino, 300);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_FILE);

    return true;
}

/**
 * @brief 测试 insert 函数处理无效 inode 号的场景。
 * 尝试插入 EMPTY_INO 或 DELETED_INO，期望返回 EINVAL。
 */
bool test_case_insert_invalid_ino() {
    create_hashtable(&test_table);

    // Test 1: Insert with EMPTY_INO
    int result = insert(&test_table, "invalid_empty", strlen("invalid_empty"), EMPTY_INO, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -EINVAL);
    ASSERT_EQUAL(test_table.count, 0);
    uint32_t entry_off;
    // Use compound literal for a temporary uint16_t to pass by address
    ASSERT_EQUAL(find(&test_table, "invalid_empty", &entry_off), EMPTY_INO);

    // Test 2: Insert with DELETED_INO
    result = insert(&test_table, "invalid_deleted", strlen("invalid_deleted"), DELETED_INO, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -EINVAL);
    ASSERT_EQUAL(test_table.count, 0);
    ASSERT_EQUAL(find(&test_table, "invalid_deleted", &entry_off), EMPTY_INO);

    return true;
}

/**
 * @brief 测试 insert 函数处理重复键的场景。
 * 期望在 insert 函数修改为检查重复时返回 -EEXIST。
 * 如果您的 insert 函数未修改，此测试将失败或行为异常。
 */
bool test_case_insert_duplicate_key() {
    create_hashtable(&test_table);

    int result;
    uint32_t entry_off;

    // Insert first instance
    result = insert(&test_table, "duplicate_file", strlen("duplicate_file"), 10, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 1);
    ASSERT_EQUAL(find(&test_table, "duplicate_file", &entry_off), 10);

    // Attempt to insert duplicate key (should fail if insert is modified as suggested)
    // IMPORTANT: This ASSERT_EQUAL depends on the suggested modification to your insert function
    // (adding `if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) { return -EEXIST; }`)
    result = insert(&test_table, "duplicate_file", strlen("duplicate_file"), 20, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -EEXIST); // Expected error for duplicate key
    ASSERT_EQUAL(test_table.count, 1); // Count should not change

    // Verify original entry is still there and correct
    mixfs_ino found_ino = find(&test_table, "duplicate_file", &entry_off);
    ASSERT_EQUAL(found_ino, 10);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_FILE);

    return true;
}

/**
 * @brief 测试 insert 函数处理表满的场景。
 * 填充哈希表，然后尝试插入更多项，期望返回 -ENOSPC。
 */
bool test_case_insert_full_table() {
    create_hashtable(&test_table);

    // Fill the table to MAX_HASH_TABLE_SIZE
    for (int i = 0; i < MAX_HASH_TABLE_SIZE; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "file%d", i);
        int result = insert(&test_table, name, sizeof(name), 100 + i, TEST_FILE_TYPE_FILE);
        ASSERT_EQUAL(result, 0);
        ASSERT_EQUAL(test_table.count, i + 1);
        mixfs_ino found_ino;
        uint32_t entry_off;
        ASSERT_EQUAL(find(&test_table, name, &entry_off), 100 + i);
    }
    ASSERT_EQUAL(test_table.count, MAX_HASH_TABLE_SIZE);

    // Try to insert one more item (should fail with -ENOSPC)
    int result = insert(&test_table, "overflow_file", strlen("overflow_file"), 999, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -ENOSPC);
    ASSERT_EQUAL(test_table.count, MAX_HASH_TABLE_SIZE); // Count should not change

    return true;
}

/**
 * @brief 测试 find 函数查找不存在键的场景。
 * 包括在空表和非空表中查找。
 */
bool test_case_find_non_existent() {
    create_hashtable(&test_table);

    uint32_t entry_off;

    // Find in an empty table
    mixfs_ino found_ino = find(&test_table, "non_existent", &entry_off);
    ASSERT_EQUAL(found_ino, EMPTY_INO);

    // Insert some items
    insert(&test_table, "existing_file", strlen("existing_file"), 100, TEST_FILE_TYPE_FILE);
    insert(&test_table, "existing_dir", strlen("existing_dir"), 200, TEST_FILE_TYPE_DIR);

    // Find a non-existent item in a non-empty table
    found_ino = find(&test_table, "another_non_existent", &entry_off);
    ASSERT_EQUAL(found_ino, EMPTY_INO);

    // Ensure existing items are still findable
    ASSERT_EQUAL(find(&test_table, "existing_file", &entry_off), 100);
    ASSERT_EQUAL(find(&test_table, "existing_dir", &entry_off), 200);

    return true;
}

/**
 * @brief 测试 delete_key 函数的基本功能。
 * 删除存在的键，验证 count 和 find 的结果。
 */
bool test_case_delete_key_basic() {
    create_hashtable(&test_table);

    insert(&test_table, "file_to_delete", strlen("file_to_delete"), 100, TEST_FILE_TYPE_FILE);
    insert(&test_table, "another_file", strlen("another_file"), 200, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(test_table.count, 2);

    // Test 1: Delete an existing key
    int result = delete_key(&test_table, "file_to_delete");
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 1);

    // Verify it's logically gone (find should return EMPTY_INO)
    uint32_t entry_off;
    ASSERT_EQUAL(find(&test_table, "file_to_delete", &entry_off), EMPTY_INO); // Should not be found after deletion

    // Verify other keys are still there
    ASSERT_EQUAL(find(&test_table, "another_file", &entry_off), 200);

    // Test 2: Try to delete the same key again (should fail with ENOENT as it's logically gone)
    result = delete_key(&test_table, "file_to_delete");
    ASSERT_EQUAL(result, -ENOENT); // Key is logically not found
    ASSERT_EQUAL(test_table.count, 1); // Count should remain same

    return true;
}

/**
 * @brief 测试 delete_key 函数处理不存在键的场景。
 * 包括从空表和非空表中删除不存在的键。
 */
bool test_case_delete_key_non_existent() {
    create_hashtable(&test_table);

    // Delete from empty table
    int result = delete_key(&test_table, "no_such_file");
    ASSERT_EQUAL(result, -ENOENT);
    ASSERT_EQUAL(test_table.count, 0);

    insert(&test_table, "only_one", strlen("only_one"), 10, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(test_table.count, 1);

    // Delete non-existent from non-empty table
    result = delete_key(&test_table, "different_file");
    ASSERT_EQUAL(result, -ENOENT);
    ASSERT_EQUAL(test_table.count, 1);

    return true;
}

/**
 * @brief 测试 update 函数的基本功能。
 * 更新存在的键，验证 inode 和文件类型是否改变。
 */
bool test_case_update_basic() {
    create_hashtable(&test_table);

    insert(&test_table, "file_to_update", strlen("file_to_update"), 100, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(test_table.count, 1);

    mixfs_ino found_ino;
    uint32_t entry_off;
    ASSERT_EQUAL(find(&test_table, "file_to_update", &entry_off), 100);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_FILE);

    // Test 1: Update existing key with new ino and type
    int result = update(&test_table, "file_to_update", 101, TEST_FILE_TYPE_DIR);
    ASSERT_EQUAL(result, 0);
    ASSERT_EQUAL(test_table.count, 1); // Count should remain same

    found_ino = find(&test_table, "file_to_update", &entry_off);
    ASSERT_EQUAL(found_ino, 101);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_DIR);

    return true;
}

/**
 * @brief 测试 update 函数处理不存在键的场景。
 * 包括在空表和非空表中更新不存在的键。
 */
bool test_case_update_non_existent() {
    create_hashtable(&test_table);

    // Update in empty table
    int result = update(&test_table, "no_such_file", 500, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -ENOENT);
    ASSERT_EQUAL(test_table.count, 0);

    insert(&test_table, "existing_file", strlen("existing_file"),10, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(test_table.count, 1);

    // Update non-existent in non-empty table
    result = update(&test_table, "another_file", 501, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -ENOENT);
    ASSERT_EQUAL(test_table.count, 1);

    return true;
}

/**
 * @brief 测试 update 函数处理无效新 inode 号的场景。
 * 尝试更新为 EMPTY_INO 或 DELETED_INO，期望返回 EINVAL。
 */
bool test_case_update_invalid_ino() {
    create_hashtable(&test_table);

    insert(&test_table, "test_file", strlen("test_file"), 100, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(test_table.count, 1);

    // Test 1: Update to EMPTY_INO
    int result = update(&test_table, "test_file", EMPTY_INO, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -EINVAL);
    ASSERT_EQUAL(test_table.count, 1);
    uint32_t entry_off;
    ASSERT_EQUAL(find(&test_table, "test_file", &entry_off), 100); // Original value should be preserved

    // Test 2: Update to DELETED_INO
    result = update(&test_table, "test_file", DELETED_INO, TEST_FILE_TYPE_FILE);
    ASSERT_EQUAL(result, -EINVAL);
    ASSERT_EQUAL(test_table.count, 1);
    ASSERT_EQUAL(find(&test_table, "test_file", &entry_off), 100); // Original value should be preserved

    return true;
}

/**
 * @brief 综合场景测试。
 * 包含插入、查找、删除和更新操作的组合。
 */
bool test_case_combination_scenario() {
    create_hashtable(&test_table);

    uint32_t entry_off; // Reusable variable for file type

    // Insert several items
    ASSERT_EQUAL(insert(&test_table, "itemA", strlen("itemA"), 1, TEST_FILE_TYPE_FILE), 0);
    ASSERT_EQUAL(insert(&test_table, "itemB", strlen("itemB"), 2, TEST_FILE_TYPE_DIR), 0);
    ASSERT_EQUAL(insert(&test_table, "itemC", strlen("itemC"), 3, TEST_FILE_TYPE_FILE), 0);
    ASSERT_EQUAL(test_table.count, 3);

    // Find itemA
    ASSERT_EQUAL(find(&test_table, "itemA", &entry_off), 1);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_FILE);

    // Delete itemB
    ASSERT_EQUAL(delete_key(&test_table, "itemB"), 0);
    ASSERT_EQUAL(test_table.count, 2);
    ASSERT_EQUAL(find(&test_table, "itemB", &entry_off), EMPTY_INO); // Should be gone

    // Insert new item, potentially filling deleted slot or new slot
    ASSERT_EQUAL(insert(&test_table, "itemD", strlen("itemD"), 4, TEST_FILE_TYPE_FILE), 0);
    ASSERT_EQUAL(test_table.count, 3);
    ASSERT_EQUAL(find(&test_table, "itemD", &entry_off), 4);

    // Update itemC
    ASSERT_EQUAL(update(&test_table, "itemC", 30, TEST_FILE_TYPE_DIR), 0);
    ASSERT_EQUAL(test_table.count, 3);
    ASSERT_EQUAL(find(&test_table, "itemC", &entry_off), 30);
    ASSERT_EQUAL(test_table.entries[entry_off].file_type, TEST_FILE_TYPE_DIR);

    // Delete itemA, then insert it back (should work, using original slot or new)
    ASSERT_EQUAL(delete_key(&test_table, "itemA"), 0);
    ASSERT_EQUAL(test_table.count, 2);
    ASSERT_EQUAL(find(&test_table, "itemA", &entry_off), EMPTY_INO);

    ASSERT_EQUAL(insert(&test_table, "itemA", strlen("itemA"), 10, TEST_FILE_TYPE_FILE), 0);
    ASSERT_EQUAL(test_table.count, 3);
    ASSERT_EQUAL(find(&test_table, "itemA", &entry_off), 10);

    // Fill the table and test operations
    // Note: MAX_HASH_TABLE_SIZE is 12. We have 3 items. Need MAX_HASH_TABLE_SIZE - 3 more.
    for (int i = 0; i < MAX_HASH_TABLE_SIZE - 3; ++i) {
        char name[20];
        snprintf(name, sizeof(name), "fill%d", i);
        ASSERT_EQUAL(insert(&test_table, name, sizeof(name), 1000 + i, TEST_FILE_TYPE_FILE), 0);
    }
    ASSERT_EQUAL(test_table.count, MAX_HASH_TABLE_SIZE);
    // Attempt to insert when full
    ASSERT_EQUAL(insert(&test_table, "too_much", strlen("too_much"), 9999, TEST_FILE_TYPE_FILE), -ENOSPC);

    // Try to delete a file that might cause probing during find/delete
    ASSERT_EQUAL(delete_key(&test_table, "itemC"), 0); // itemC was inode 30
    ASSERT_EQUAL(test_table.count, MAX_HASH_TABLE_SIZE - 1);
    ASSERT_EQUAL(find(&test_table, "itemC", &entry_off), EMPTY_INO);

    // Insert into the freed slot or another available slot.
    ASSERT_EQUAL(insert(&test_table, "new_itemC", strlen("new_itemC"), 33, TEST_FILE_TYPE_FILE), 0);
    ASSERT_EQUAL(test_table.count, MAX_HASH_TABLE_SIZE); // Back to full
    ASSERT_EQUAL(find(&test_table, "new_itemC", &entry_off), 33);

    return true;
}


// --- 测试运行器 ---
void run_hashtable_tests(void) {

    TEST_SUITE_START("Hash Table Tests");

    // Run each test case
    TEST_CASE("test case create hashtable",create_hashtable);
    TEST_CASE("test case insert basic",insert_basic);
    TEST_CASE("test case insert invalid ino",insert_invalid_ino);
    TEST_CASE("test case insert duplicate key",insert_duplicate_key); // This test depends on insert preventing duplicates
    TEST_CASE("test case insert full table",insert_full_table);
    TEST_CASE("test case find non existent",find_non_existent);
    TEST_CASE("test case delete key basic",delete_key_basic);
    TEST_CASE("test case delete key non existent",delete_key_non_existent);
    TEST_CASE("test case update basic",update_basic);
    TEST_CASE("test case update non existent",update_non_existent);
    TEST_CASE("test case update invalid ino",update_invalid_ino);
    TEST_CASE("test case combination scenario",combination_scenario);

    TEST_SUITE_END();
}


