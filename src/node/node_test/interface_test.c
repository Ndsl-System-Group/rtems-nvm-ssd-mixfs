
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#include <dirent.h>   // For struct dirent, DT_DIR, DT_REG
#include <sys/stat.h> // For S_IFDIR, S_IFREG
#include <unistd.h>   // For O_RDONLY, O_WRONLY etc. (or <fcntl.h>)
#include <fcntl.h>    // For O_RDONLY
#include <time.h>


// #define build_time( TB, MON, DAY, YR, HR, MIN, SEC, TK ) \
//   { (TB)->year   = YR;  \
//     (TB)->month  = MON; \
//     (TB)->day    = DAY; \
//     (TB)->hour   = HR;  \
//     (TB)->minute = MIN; \
//     (TB)->second = SEC; \
//     (TB)->ticks  = TK; }


// 包含您的 MixFS 头文件
#include "mixfs_file_systerm.h" 

// 包含测试框架
#include "test_runner.h"

// --- 全局文件系统实例和辅助函数 (模拟 MixFS 运行环境) ---
static mixfs_file_system_t test_mixfs_instance;

// 假设的根目录 inode 号 为0 (为了测试方便，使用 0 作为合法 inode 号)
#define ROOT_INODE_NO 0 

// 模拟的 inode 位图 (索引 i 对应一个 inode)
// 现在用于追踪 malloc 的 inode
static bool g_inode_allocated_bitmap[MAX_INODE_COUNT];
static mixfs_ino g_allocated_inos[MAX_INODE_COUNT]; // 存储分配的 inode 地址
static int g_allocated_ino_count = 0; // 追踪已分配 inode 的数量

// --- 模拟 MixFS 内部辅助函数 ---

// 模拟 inode 分配，返回模拟的 NVM 地址作为 ino
// 注意：这个函数现在返回 malloc 出来的地址。
static mixfs_ino mixfs_allocate_inode_for_test(mixfs_file_system_t* fs_ptr){
    if (g_allocated_ino_count >= MAX_INODE_COUNT) {
        printf("mixfs_allocate_inode_for_test: MAX_INODE_COUNT exceeded.\n");
        return EMPTY_INO; // 空间不足
    }
    
    mixfs_dinode_t* dinode_ptr = malloc(sizeof(mixfs_dinode_t));
    if (!dinode_ptr) {
        printf("mixfs_allocate_inode_for_test: malloc failed for dinode.\n");
        return EMPTY_INO;
    }
    memset(dinode_ptr, 0, sizeof(mixfs_dinode_t)); // 清零新分配的内存

    mixfs_ino allocated_ino = (mixfs_ino)(uintptr_t)dinode_ptr;
    g_allocated_inos[g_allocated_ino_count] = allocated_ino;
    g_inode_allocated_bitmap[g_allocated_ino_count] = true; // 标记为已分配
    g_allocated_ino_count++;

    return allocated_ino; // 返回 malloc 出来的地址作为 ino
}

// 模拟 inode 释放
static void mixfs_free_inode_for_test(mixfs_ino ino_addr) {
    if (ino_addr == EMPTY_INO || ino_addr == DELETED_INO || ino_addr == 0) return; // Invalid ino
    for (int i = 0; i < g_allocated_ino_count; ++i) {
        if (g_allocated_inos[i] == ino_addr) {
            g_inode_allocated_bitmap[i] = false; // 标记为未分配
            g_allocated_inos[i] = EMPTY_INO; // 清空记录
            free((void*)(uintptr_t)ino_addr); // 释放内存
            return;
        }
    }
}

// 模拟 MixFS_inode_init (创建时初始化 inode 内容)
// ino_val 是 malloc 返回的地址
static void* mixfs_init_inode_for_test(mixfs_file_system_t* fs_ptr, mixfs_ino ino_val, uint16_t mode, uint32_t owner) {
    mixfs_inode_head_t* inode_head = MIXFS_GET_INODE_HEAD_PTR(ino_val); 
    ASSERT_NOT_NULL(inode_head); // Assert it's not NULL after conversion
    
    // 初始化 inode 头部
    memset(inode_head, 0, sizeof(mixfs_inode_head_t));
    inode_head->mode = mode;
    inode_head->links = 1; // Initial link count
    inode_head->std_uid = owner;
    inode_head->atime = 1; // Mock times
    inode_head->mtime = 1;
    inode_head->ctime = 1;
    inode_head->reference_count = 0;

    // 根据 mode 初始化其特有部分
    if (S_ISDIR(mode)) {
        mixfs_dinode_t* dinode = (mixfs_dinode_t*)inode_head;
        inode_head->size = sizeof(HashTable_t); // Size of internal hash table
        create_hashtable(&dinode->hash_table);
        return dinode; // 返回 dinode 指针
    } else if (S_ISREG(mode)) {
        mixfs_finode_t* finode = (mixfs_finode_t*)inode_head;
        inode_head->size = 0; // Regular file initially empty
        // ... 初始化 finode 的 mapping_table 或 data_buffer ...
        return finode; // 返回 finode 指针
    }
    printf("mixfs_init_inode_for_test: WARNING: Unknown inode mode 0x%x\n", mode);
    return NULL;
}

// 模拟 mixfs_is_ino_allocated (根据 ino 地址查找其分配状态)
static bool mixfs_is_ino_allocated(mixfs_file_system_t* fs_ptr, mixfs_ino ino_addr) {
    if (ino_addr == EMPTY_INO || ino_addr == DELETED_INO || ino_addr == 0) return false;
    for (int i = 0; i < g_allocated_ino_count; ++i) { // 只遍历已记录的分配
        if (g_allocated_inos[i] == ino_addr) {
            return g_inode_allocated_bitmap[i]; // 检查位图
        }
    }
    return false; // 地址不在分配范围内
}

// 在每个测试用例结束时调用，清理 malloc 的 inode
static void cleanup_test_inodes(void) {
    for (int i = 0; i < g_allocated_ino_count; ++i) {
        if (g_inode_allocated_bitmap[i]) { // 如果仍被标记为已分配
            free((void*)(uintptr_t)g_allocated_inos[i]);
            g_inode_allocated_bitmap[i] = false;
        }
        g_allocated_inos[i] = EMPTY_INO; // 清空记录
    }
    g_allocated_ino_count = 0; // 重置计数
}


// --- 测试启动函数 ---
static void initialize_mixfs_test_env(void) {
    printf("Initializing MixFS test environment...\n");
    
    // 初始化文件系统结构
    memset(&test_mixfs_instance, 0, sizeof(mixfs_file_system_t));
    test_mixfs_instance.inode_count = MAX_INODE_COUNT;
    test_mixfs_instance.block_size = MAX_BLOCK_SIZE; 
    
    // 初始化全局文件系统锁
    rtems_recursive_mutex_init(&test_mixfs_instance.fs_lock, "Globalmixfs_lock");

    // 初始化模拟的 inode 分配器
    cleanup_test_inodes(); // 确保开始前是干净的
    printf("MixFS test environment initialized.\n");
}


// --- TEST CASE: is_dir function ---
bool test_case_is_dir(void) {
    printf("  Testing is_dir()...\n");

    mixfs_file_system_t *fs = &test_mixfs_instance; // 获取 FS 实例

    mixfs_lock(fs); // 加锁
    // Test with NULL node
    ASSERT_FALSE(is_dir(NULL));

    // Create a directory inode
    mixfs_dinode_t* dir_node = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(dir_node);
    ASSERT_TRUE(is_dir(dir_node)); // Should be true for a directory

    // Create a regular file inode
    mixfs_finode_t* file_node =  (mixfs_finode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFREG | 0644, 0);
    ASSERT_NOT_NULL(file_node);
    ASSERT_FALSE(is_dir(file_node)); // Should be false for a file

    mixfs_unlock(fs); // 解锁
    printf("  is_dir() test passed.\n");
    return true;
}

// --- Test Case: FindEntryInDirNode function ---
bool test_case_FindEntryInDirNode(void) {
    printf("  Testing FindEntryInDirNode()...\n");

    mixfs_file_system_t *fs = &test_mixfs_instance; // 获取 FS 实例

    // 1. Setup: Create a directory inode and populate it
    mixfs_dinode_t* root_dir = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(root_dir);

    mixfs_inode_head_t* file_a_node =mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFREG | 0644, 0);
    ASSERT_NOT_NULL(file_a_node);
    mixfs_ino file_a_ino = MIXFS_GET_INO_FROM_HEAD_PTR(file_a_node);

    mixfs_inode_head_t* subdir_b_node = mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(subdir_b_node);
    mixfs_ino subdir_b_ino = MIXFS_GET_INO_FROM_HEAD_PTR(subdir_b_node);

    mixfs_lock(fs); // Global lock for hash table ops
    insert(&root_dir->hash_table, "file_a.txt", strlen("file_a.txt"), file_a_ino, S_IFREG);
    insert(&root_dir->hash_table, "subdir_b", strlen("subdir_b"), subdir_b_ino, S_IFDIR);
    mixfs_unlock(fs);

    // Variables to receive results
    void* found_node_ptr = NULL;
    int ret;

    mixfs_lock(fs); // Global lock for FindEntryInDirNode (since it doesn't lock itself)
    // Test 1: Find an existing file
    printf("    Finding 'file_a.txt'...\n");
    char *name ="file_a.txt";
    ret = FindEntryInDirNode(root_dir, &found_node_ptr, name);
    ASSERT_EQUAL(ret, true); // Should succeed
    ASSERT_NOT_NULL(found_node_ptr);
    ASSERT_EQUAL(MIXFS_GET_FINO_FROM_PTR((mixfs_finode_t*)found_node_ptr), file_a_ino);
    ASSERT_FALSE(is_dir(found_node_ptr)); // Ensure it's not a directory

    // Test 2: Find an existing directory
    printf("    Finding 'subdir_b'...\n");
    found_node_ptr = NULL; // Reset
    ret = FindEntryInDirNode(root_dir, &found_node_ptr, "subdir_b");
    ASSERT_EQUAL(ret, true); // Should succeed
    ASSERT_NOT_NULL(found_node_ptr);
    ASSERT_EQUAL(MIXFS_GET_DINO_FROM_PTR((mixfs_dinode_t*)found_node_ptr), subdir_b_ino);
    ASSERT_TRUE(is_dir(found_node_ptr)); // Ensure it's a directory

    // Test 3: Find non-existent entry
    printf("    Finding 'non_existent.txt' (should fail)...\n");
    found_node_ptr = NULL; // Reset
    ret = FindEntryInDirNode(root_dir, &found_node_ptr, "non_existent.txt");
    ASSERT_EQUAL(ret, false);
    ASSERT_EQUAL(errno, ENOENT);
    ASSERT_NULL(found_node_ptr); // Output pointer should remain NULL

    // Test 4: Find with NULL token
    printf("    Finding with NULL token (should fail)...\n");
    found_node_ptr = NULL; // Reset
    ret = FindEntryInDirNode(root_dir, &found_node_ptr, NULL);
    ASSERT_EQUAL(ret, false);
    ASSERT_EQUAL(errno, EINVAL);
    ASSERT_NULL(found_node_ptr);

    // Test 5: Find with empty token
    printf("    Finding with empty token (should fail)...\n");
    found_node_ptr = NULL; // Reset
    ret = FindEntryInDirNode(root_dir, &found_node_ptr, "");
    ASSERT_EQUAL(ret, false);
    ASSERT_EQUAL(errno, EINVAL);
    ASSERT_NULL(found_node_ptr);

    // Test 6: Find with NULL dir_node
    printf("    Finding with NULL dir_node (should fail)...\n\n");
    found_node_ptr = NULL; // Reset
    ret = FindEntryInDirNode(NULL, &found_node_ptr, "some_file");
    ASSERT_EQUAL(ret, false);
    ASSERT_EQUAL(errno, EINVAL);
    ASSERT_NULL(found_node_ptr);

    // Test 7: Find with NULL output pointers
    printf("    Finding with NULL output pointers (should fail)...\n");
    ret = FindEntryInDirNode(root_dir, NULL, "file_a.txt"); // node_ptr is NULL
    ASSERT_EQUAL(ret, false);
    ASSERT_EQUAL(errno, EINVAL);
    
    mixfs_unlock(fs); // Global lock for FindEntryInDirNode (since it doesn't lock itself)

    printf("  FindEntryInDirNode() test passed.\n");
    return true;
}


bool test_case_check_flag(void) {
    printf("  Testing check_flag()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL 输入测试
    bool res=check_flag(NULL, S_IFDIR);
    ASSERT_EQUAL(res, false);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. 非目录 inode 测试
    mixfs_finode_t* file_node = (mixfs_finode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFREG | 0644, 0);
    ASSERT_NOT_NULL(file_node);
    res = check_flag((mixfs_dinode_t*)file_node, S_IFREG);
    ASSERT_EQUAL(res, false);
    ASSERT_EQUAL(errno, ENOTDIR);

    // 3. 目录 inode 测试：包含指定 flag
    mixfs_dinode_t* dir_node1 = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(dir_node1);
    res = check_flag(dir_node1, S_IFDIR);
    ASSERT_EQUAL(res, true);

    // 4. 目录 inode 测试：不包含指定 flag
    mixfs_dinode_t* dir_node2 = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0700, 0);
    ASSERT_NOT_NULL(dir_node2);
    res = check_flag(dir_node2, S_IWOTH);
    ASSERT_EQUAL(res, false); // 测试其他用户写权限（应该不存在）

    mixfs_unlock(fs);
    printf("  check_flag() test passed.\n");
    return true;
}



// --- Test Case: fchmod ---
bool test_case_mixfs_fchmod(void) {
    printf("  Testing fchmod()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL node 测试
    errno = 0;
    void* null_ptr=NULL;
    int res = mixfs_fchomd(null_ptr, S_IFDIR | 0700);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. 正常修改模式
    mixfs_dinode_t* dir_node = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs,
        mixfs_allocate_inode_for_test(fs),
        S_IFDIR | 0755,
        123);
    ASSERT_NOT_NULL(dir_node);
    errno = 0;
    time_t before = ((mixfs_inode_head_t*)dir_node)->ctime;
    // printf("-------------------------------------the ctime of this node is %llu\n",((mixfs_inode_head_t*)dir_node)->ctime);

    int ret = mixfs_fchomd(dir_node, S_IFDIR | 0700);
    ASSERT_EQUAL(ret, 0);
    ASSERT_EQUAL(((mixfs_inode_head_t*)dir_node)->mode, S_IFDIR | 0700);
    // ctime 应该被更新，现在大于或等于之前的值
    ASSERT_TRUE(((mixfs_inode_head_t*)dir_node)->ctime >= before);
    // printf("-------------------------------------the ctime of this node is %llu\n",((mixfs_inode_head_t*)dir_node)->ctime);

    mixfs_unlock(fs);
    printf("  fchmod() test passed.\n");
    return true;
}


// --- Test Case: mixfs_chown ---
bool test_case_mixfs_chown(void) {
    printf("  Testing mixfs_chown()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL node 测试
    errno = 0;
    ASSERT_EQUAL(mixfs_chown(NULL, 1000, 2000), -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. 正常修改 owner 和 group
    mixfs_dinode_t* dir_node = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs,
        mixfs_allocate_inode_for_test(fs),
        S_IFDIR | 0755,
        500);
    ASSERT_NOT_NULL(dir_node);
    mixfs_inode_head_t* head = (mixfs_inode_head_t*)dir_node;

    errno = 0;
    head->std_uid = 0;
    head->std_gid = 0;
    time_t before = head->ctime;

    int ret = mixfs_chown(dir_node, 1001, 3002);
    ASSERT_EQUAL(ret, 0);
    ASSERT_EQUAL(head->std_uid, 1001);
    ASSERT_EQUAL(head->std_gid, 3002);
    ASSERT_TRUE(head->ctime >= before);

    mixfs_unlock(fs);
    printf("  mixfs_chown() test passed.\n");
    return true;
}


// --- Test Case: release_reference ---
bool test_case_release_reference(void) {
    printf("  Testing release_reference()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL 节点
    errno = 0;
    int res = release_reference(NULL);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. reference_count == 0 的节点
    // 模拟 inode 并将 reference_count 初始化为 0（默认 mixfs_init 初始化即为 0）
    mixfs_dinode_t* dinode = (mixfs_dinode_t*)mixfs_init_inode_for_test(
        fs,
        mixfs_allocate_inode_for_test(fs),
        S_IFDIR | 0755,
        100);
    ASSERT_NOT_NULL(dinode);

    errno = 0;
    res = release_reference(dinode);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 3. 正常情况：reference_count > 0
    // 手动增加 reference_count
    mixfs_inode_head_t* head = (mixfs_inode_head_t*)dinode;
    head->reference_count = 2;

    errno = 0;
    res = release_reference(dinode);
    ASSERT_EQUAL(res, 0);
    ASSERT_EQUAL(head->reference_count, 1);

    // 再执行一次，reference_count 从 1 变为 0
    errno = 0;
    res = release_reference(dinode);
    ASSERT_EQUAL(res, 0);
    ASSERT_EQUAL(head->reference_count, 0);

    // 再次调用应当失败
    errno = 0;
    res = release_reference(dinode);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    mixfs_unlock(fs);
    printf("  release_reference() test passed.\n");
    return true;
}


// --- Test Case: del_entry ---
bool test_case_del_entry(void) {
    printf("  Testing del_entry()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL dir_node
    errno = 0;
    int res = del_entry(NULL, 0);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. entry_off 越界
    mixfs_dinode_t* dir = (mixfs_dinode_t*)mixfs_init_inode_for_test(fs,
        mixfs_allocate_inode_for_test(fs),
        S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(dir);
    errno = 0;
    res = del_entry(dir, MAX_HASH_TABLE_SIZE + 1);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 3. 区域存在但为空（EMPTY_INO）
    errno = 0;
    res = del_entry(dir, 5);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, ENOENT);

    // 4. 插入一个条目，然后成功删除
    // 插入使用哈希表插入你的 insert 方法
    mixfs_ino ino = mixfs_allocate_inode_for_test(fs);
    mixfs_inode_head_t* entry_head = mixfs_init_inode_for_test(fs, ino, S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(entry_head);
    insert(&dir->hash_table, "foo", strlen("foo"), ino, S_IFDIR);
    // 找到 slot offset
    uint32_t off;
    find(&dir->hash_table, "foo", &off);
    // 要确保 off < MAX_HASH_TABLE_SIZE
    errno = 0;
    res = del_entry(dir, off);
    ASSERT_EQUAL(res, 0);
    // 再次删除同一 off 应失败
    errno = 0;
    res = del_entry(dir, off);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, ENOENT);

    mixfs_unlock(fs);
    printf("  del_entry() test passed.\n");
    return true;
}


// --- Test Case: add_entry ---
bool test_case_add_entry(void) {
    printf("  Testing add_entry()...\n");

    mixfs_file_system_t* fs = &test_mixfs_instance;
    mixfs_lock(fs);

    // 1. NULL dir_node
    errno = 0;
    mixfs_inode_head_t dummy;
    int res = add_entry(NULL, &dummy, "foo", strlen("foo"));
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 2. NULL entry_node
    mixfs_dinode_t* dir = (mixfs_dinode_t*)mixfs_init_inode_for_test(
        fs, mixfs_allocate_inode_for_test(fs), S_IFDIR | 0755, 0);
    ASSERT_NOT_NULL(dir);
    errno = 0;
    res = add_entry(dir, NULL, "foo", strlen("foo"));
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 3. Empty name ("")
    errno = 0;
    res = add_entry(dir, &dummy, "", 0);
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EINVAL);

    // 4. 正常添加一个 entry
    mixfs_inode_head_t* entry_head = mixfs_init_inode_for_test(
        fs,
        mixfs_allocate_inode_for_test(fs),
        S_IFREG | 0644,
        0);
    ASSERT_NOT_NULL(entry_head);
    const char* name = "file_x";
    errno = 0;
    res = add_entry(dir, entry_head, name, strlen(name));
    ASSERT_EQUAL(res, 0);

    // 验证哈希表内是否能找到插入项
    uint32_t entry_off;
    mixfs_ino found_ino = find(&dir->hash_table, name, &entry_off);
    ASSERT_EQUAL(found_ino, MIXFS_GET_INO_FROM_HEAD_PTR(entry_head));

    // 5. 重复添加同一个 name 应失败
    errno = 0;
    res = add_entry(dir, entry_head, name, strlen(name));
    ASSERT_EQUAL(res, -1);
    ASSERT_EQUAL(errno, EEXIST);

    mixfs_unlock(fs);
    printf("  add_entry() test passed.\n");
    return true;
}





// --- Main Test Suite Runner ---
void fs_interface_tests(void) {

    // rtems_status_code status;
    // rtems_time_of_day time;
    // build_time( &time, 8, 7, 2025, 9, 0, 0, 0 );
    // status = rtems_clock_set( &time );
    // if(status != 0) printf("fail to init clock\n");
    // // --- 添加这里来测试时钟是否在走 ---
    // printf("--- Testing if clock is ticking ---\n");
    // for (int i = 0; i < 5; ++i) {
    //     struct timespec current_ts;
    //     rtems_clock_get_realtime(&current_ts);
    //     printf("Current time (iteration %d): %ld.%09ld\n", i, current_ts.tv_sec, current_ts.tv_nsec);
    //     sleep(1); // 延迟一秒 (RTEMS tick)
    // }
    // printf("--- Clock test finished ---\n");
    // // ------------------------------------




    TEST_SUITE_START("MixFS Directory Operations");

    initialize_mixfs_test_env(); // 每次测试套件开始前初始化环境

    TEST_CASE("test case is_dir",is_dir);
    TEST_CASE("test case FindEntryInDirNode",FindEntryInDirNode);
    TEST_CASE("test case check_flag", check_flag);
    TEST_CASE("test case fchmod", mixfs_fchmod);
    TEST_CASE("test case mixfs_chown", mixfs_chown);
    TEST_CASE("test case release_reference", release_reference);
    TEST_CASE("test case del_entry", del_entry);
    TEST_CASE("test case add_entry", add_entry);

  
    TEST_SUITE_END();
}