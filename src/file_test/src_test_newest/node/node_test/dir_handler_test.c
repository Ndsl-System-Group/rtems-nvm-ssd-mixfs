#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>   
#include <sys/stat.h> 
#include <unistd.h>   

#include "mixfs_file_systerm.h" 

#include "test_runner.h"

// --- 全局文件系统实例和辅助函数 (模拟 MixFS 运行环境) ---
static mixfs_file_system_t g_mixfs_instance;

// 假设的根目录 inode 号 为1
#define ROOT_INODE_NO 1 

// // 模拟的 NVM 存储区域 (全局数组)
// mixfs_dinode_t g_nvm_inodes_storage[MAX_INODE_COUNT];

// 模拟的 inode 位图
static bool g_inode_allocated_bitmap[MAX_INODE_COUNT];


// 模拟 mixfs_get_inode_ptr 和 MIXFS_GET_DINODE_PTR
// 因为 inode 号就是地址，我们需要一个模拟的地址映射
static mixfs_ino simulated_ino_to_address[MAX_INODE_COUNT];
static mixfs_ino next_simulated_address = 0x00200000; // 从某个模拟地址开始分配


// --- 模拟 MixFS 内部辅助函数 ---

// 模拟 inode 分配，返回模拟的 NVM 地址作为 ino
static mixfs_ino mixfs_allocate_inode_for_test(mixfs_file_system_t* fs_ptr) {
    // 标记为被分配，用 address 作为唯一标识
    for (int i = 0; i < MAX_INODE_COUNT; i++) {
        if (simulated_ino_to_address[i] == 0) {
            mixfs_dinode_t* dinode = malloc(sizeof(mixfs_dinode_t));
            if (!dinode) return EMPTY_INO;
            memset(dinode, 0, sizeof(*dinode));
            simulated_ino_to_address[i] = (mixfs_ino)(uintptr_t)dinode;
            g_inode_allocated_bitmap[i] = true;
            return simulated_ino_to_address[i];
        }
    }
    return EMPTY_INO; // 空间不足
}

// 模拟 MixFS_inode_init (创建时初始化 inode 内容)
// This must be called under global lock
static mixfs_dinode_t* mixfs_init_dir_inode_for_test(mixfs_file_system_t* fs_ptr, mixfs_ino ino_val, uint16_t mode, uint32_t owner) {
    mixfs_dinode_t* dinode =  MIXFS_GET_DINODE_PTR(ino_val); // ino_val is already the address
    
    // 初始化 inode 头部
    memset(&dinode->inode_head, 0, sizeof(mixfs_inode_head_t));
    dinode->inode_head.mode = mode;
    dinode->inode_head.links = 1; // Initial link count
    dinode->inode_head.std_uid = owner;
    dinode->inode_head.size = sizeof(HashTable_t); // Size of internal hash table
    dinode->inode_head.atime = 1; // Mock times
    dinode->inode_head.mtime = 1;
    dinode->inode_head.ctime = 1;
    dinode->inode_head.reference_count = 0; // No open references yet

    // 初始化哈希表
    create_hashtable(&dinode->hash_table);
    
    return dinode;
}

// 模拟 mixfs_is_ino_allocated (在 mixfs_inode_lock_and_get 中使用)
// 根据 ino (地址) 查找其在位图中的索引
static bool mixfs_is_ino_allocated(mixfs_file_system_t* fs_ptr, mixfs_ino ino_addr) {
    for (int i = 0; i < MAX_INODE_COUNT; ++i) {
        if (simulated_ino_to_address[i] == ino_addr) {
            return g_inode_allocated_bitmap[i]; // 检查位图
        }
    }
    return false; // 地址不在分配范围内
}


// --- 测试启动函数 ---
static void initialize_mixfs_test_env(void) {
    printf("Initializing MixFS test environment...\n");
    
    // 初始化文件系统结构
    memset(&g_mixfs_instance, 0, sizeof(mixfs_file_system_t));
    g_mixfs_instance.inode_count = MAX_INODE_COUNT;
    // 模拟的块大小，与 inode 结构中的定义一致
    g_mixfs_instance.block_size = MAX_BLOCK_SIZE; 
    
    // 初始化全局文件系统锁
   rtems_recursive_mutex_init(&g_mixfs_instance.fs_lock, "GlobalMixFSLock");

    // 初始化模拟的 inode 分配器
    memset(g_inode_allocated_bitmap, 0, sizeof(g_inode_allocated_bitmap));
    memset(simulated_ino_to_address, 0, sizeof(simulated_ino_to_address));
    next_simulated_address = 0x10000; // 重置模拟地址分配器

    printf("MixFS test environment initialized.\n");
}


// --- 测试用例函数声明 ---
bool test_case_dir_open_success(void);
bool test_case_dir_open_failure(void);
bool test_case_dir_read_basic(void);
bool test_case_dir_read_multiple(void);
bool test_case_dir_read_empty(void);
bool test_case_dir_fstat_basic(void);


// --- TEST CASE: MixFS_dir_open 成功场景 ---
bool test_case_dir_open_success(void) {
    printf("  Testing MixFS_dir_open (success scenarios)...\n");

    // 1. 创建根目录 (模拟 mkfs)
    mixfs_ino root_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(root_ino_addr != 0);
    mixfs_dinode_t* root_dinode = mixfs_init_dir_inode_for_test(
        &g_mixfs_instance, root_ino_addr, MIXFS_S_IFDIR | 0755, 0 // MIXFS_S_IFDIR is mode for directory
    );
    ASSERT_NOT_NULL(root_dinode);

    // 2. 准备 rtems_libio_t (模拟 VFS 传递的参数)
    rtems_libio_t *mock_iop = malloc(sizeof(rtems_libio_t));
    memset(mock_iop, 0, sizeof(mock_iop));

    // 假设 VFS 已经将 inode 地址存储在 pathinfo.node_access
    mock_iop->pathinfo.node_access = (void*)root_ino_addr; 
    mock_iop->pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop->pathinfo.mt_entry->fs_info = &g_mixfs_instance;
 
    // 3. 调用 MixFS_dir_open
    int ret = rtems_MixFS_dir_open(mock_iop, "/", O_RDONLY, 0);
    ASSERT_EQUAL(ret, 0); // 应该成功
    // 4. 验证 MixFS_dir_open 的效果
    // 根目录的 inode 模式应该是 MIXFS_S_IFDIR
    mixfs_dinode_t* opened_dinode = (mixfs_dinode_t*)root_ino_addr;
    ASSERT_TRUE(MIXFS_S_ISDIR(opened_dinode->inode_head.mode));
    // iop->offset 应该被设置为 0
    ASSERT_EQUAL(mock_iop->offset, 0);
    // reference_count 应该增加 (需要手动在 MixFS_dir_open 里加上)
    // opened_dinode->inode_head.reference_count++; // 这个在函数内部完成

    // 5. 模拟关闭 (减少 reference_count)
    // 实际的 MixFS_dir_close 应该有类似的逻辑
    // 为了测试，手动减少 reference_count
    opened_dinode->inode_head.reference_count = 0;

    printf("  MixFS_dir_open success test passed.\n");
    return true;
}

// --- TEST CASE: MixFS_dir_open 失败场景 ---
bool test_case_dir_open_failure(void) {
    printf("  Testing MixFS_dir_open (failure scenarios)...\n");
    
    // 1. 模拟一个无效的 inode 号 (超出 MAX_INODE_COUNT)
    rtems_libio_t mock_iop_invalid_ino;
    memset(&mock_iop_invalid_ino, 0, sizeof(mock_iop_invalid_ino));
    mock_iop_invalid_ino.pathinfo.node_access = (void*)(0); // 无效地址
    mock_iop_invalid_ino.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop_invalid_ino.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

    int ret = rtems_MixFS_dir_open(&mock_iop_invalid_ino, "/invalid", O_RDONLY, 0);
    ASSERT_EQUAL(ret, -1);
    ASSERT_EQUAL(errno, EIO); // Should be EIO or ENOENT depending on MixFS_GET_DINODE_PTR impl

    // 2. 模拟打开一个文件而不是目录
    mixfs_ino file_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(file_ino_addr != 0);
    mixfs_dinode_t* file_dinode = mixfs_init_dir_inode_for_test( // 初始化为文件类型
        &g_mixfs_instance, file_ino_addr, MIXFS_S_IFREG | 0644, 0 // MIXFS_S_IFREG for regular file
    );
    ASSERT_NOT_NULL(file_dinode);

    rtems_libio_t mock_iop_is_file;
    memset(&mock_iop_is_file, 0, sizeof(mock_iop_is_file));
    mock_iop_is_file.pathinfo.node_access = (void*)file_ino_addr;
    mock_iop_is_file.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop_is_file.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

    ret = rtems_MixFS_dir_open(&mock_iop_is_file, "/file", O_RDONLY, 0);
    ASSERT_EQUAL(ret, -1);
    ASSERT_EQUAL(errno, ENOTDIR); // Should return ENOTDIR

    printf("  MixFS_dir_open failure test passed.\n");
    return true;
}


// --- TEST CASE: MixFS_dir_read 基本场景 ---
bool test_case_dir_read_basic(void) {
    printf("  Testing MixFS_dir_read (basic)...\n");
    
    // 1. 创建并初始化一个目录 inode
    mixfs_ino dir_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(dir_ino_addr != 0);
    mixfs_dinode_t* dir_dinode = mixfs_init_dir_inode_for_test(
        &g_mixfs_instance, dir_ino_addr, MIXFS_S_IFDIR | 0755, 0
    );
    ASSERT_NOT_NULL(dir_dinode);

    // 2. 向目录中插入一些文件
    printf("  Inserting entries into mock directory...\n");
    // insert 函数签名是 insert(table, name, ino, file_type)
    // 插入到 dir_dinode->hash_table
    insert(&dir_dinode->hash_table, ".",strlen(".") ,ROOT_INODE_NO, MIXFS_S_IFDIR); // current dir
    insert(&dir_dinode->hash_table, "..",strlen(".."), ROOT_INODE_NO, MIXFS_S_IFDIR); // parent dir
    insert(&dir_dinode->hash_table, "file_a.txt", strlen("file_a.txt"),100, MIXFS_S_IFREG);
    insert(&dir_dinode->hash_table, "subdir_x",strlen("subdir_x") ,101, MIXFS_S_IFDIR);
    // 插入一个会被删除的项，然后删除它，以测试 DELETED_INO
    insert(&dir_dinode->hash_table, "temp_del.txt", strlen("temp_del.txt"),102, MIXFS_S_IFREG);
    delete_key(&dir_dinode->hash_table, "temp_del.txt");

    // 3. 准备 rtems_libio_t 和缓冲区
    rtems_libio_t mock_iop;
    memset(&mock_iop, 0, sizeof(mock_iop));
    mock_iop.pathinfo.node_access = (void*)dir_ino_addr;
    mock_iop.offset = 0; // 从目录开头读取
    mock_iop.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

    struct dirent read_buffer[5]; // 最多读取 5 个 dirent
    ssize_t bytes_read;
    int entries_count = 0;

    printf("  Reading directory entries...\n");
    do {
        // 每次读取一个 struct dirent 的大小
        bytes_read = rtems_MixFS_dir_read(&mock_iop, &read_buffer[entries_count], \
                                            sizeof(struct dirent));
        if (bytes_read == sizeof(struct dirent)) {
            struct dirent *entry = (struct dirent *)&read_buffer[entries_count];

            printf("Read: dirent_ptr->d_ino: %lu, dirent_ptr->d_name:: %s, dirent_ptr->d_off: %ld,dirent_ptr->d_type: %s, dirent_ptr->d_reclen: %d, dirent_ptr->d_namlen: %u\n",\
                    (unsigned long)entry->d_ino, entry->d_name, (long)entry->d_off, \
                    (entry->d_type == DT_DIR ? "DIR" : (entry->d_type == DT_REG ? "FILE" : "UNKNOWN")),
                    entry->d_reclen, entry->d_namlen);

            entries_count++;
        } else if (bytes_read == 0) {
            printf("    End of directory.\n");
            break; // End of directory
        } else { // bytes_read == -1
            printf("    Error reading directory: %s\n", strerror(errno));
            return false;
        }
    } while (entries_count < 5); // 限制读取次数

    ASSERT_TRUE(entries_count >= 4); // 至少应该读取到 4 个有效条目 (., .., file_a, subdir_x)

    // 验证读取到的内容
    // (这部分需要根据哈希冲突和插入顺序灵活调整，这里只做简单验证)
    ASSERT_EQUAL(read_buffer[0].d_ino, ROOT_INODE_NO);
    ASSERT_TRUE(strcmp(read_buffer[0].d_name, ".") == 0);
    ASSERT_EQUAL(read_buffer[0].d_type, DT_DIR);
    ASSERT_EQUAL(read_buffer[1].d_type, DT_DIR);
    ASSERT_EQUAL(read_buffer[2].d_type, DT_DIR);
    ASSERT_EQUAL(read_buffer[3].d_type, DT_REG);

    printf("  MixFS_dir_read basic test passed.\n");
    return true;
}

// --- TEST CASE: MixFS_dir_read 批量读取 ---
bool test_case_dir_read_multiple(void) {
    printf("  Testing MixFS_dir_read (multiple entries)...\n");

    mixfs_ino dir_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(dir_ino_addr != 0);
    mixfs_dinode_t* dir_dinode = mixfs_init_dir_inode_for_test(
        &g_mixfs_instance, dir_ino_addr, MIXFS_S_IFDIR | 0755, 0
    );
    ASSERT_NOT_NULL(dir_dinode);

    insert(&dir_dinode->hash_table, "f1", strlen( "f1"), 10, MIXFS_S_IFREG);
    insert(&dir_dinode->hash_table, "f2", strlen( "f2"), 20, MIXFS_S_IFREG);
    insert(&dir_dinode->hash_table, "d1", strlen( "d1"), 30, MIXFS_S_IFDIR);
    insert(&dir_dinode->hash_table, "f3", strlen( "f3"), 40, MIXFS_S_IFREG);

    rtems_libio_t mock_iop;
    memset(&mock_iop, 0, sizeof(mock_iop));
    mock_iop.pathinfo.node_access = (void*)dir_ino_addr;
    mock_iop.offset = 0; // 从目录开头读取
    mock_iop.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

    struct dirent read_buffer[10]; // 缓冲区可容纳 10 个 dirent
    ssize_t total_bytes_read;

    printf("  Reading multiple directory entries at once...\n");
    // 一次性读取最多 10 个条目
    total_bytes_read = rtems_MixFS_dir_read(&mock_iop, read_buffer, sizeof(read_buffer));
    
    ASSERT_TRUE(total_bytes_read > 0);
    ASSERT_TRUE(total_bytes_read <= sizeof(read_buffer));

    int entries_read = total_bytes_read / sizeof(struct dirent);
    printf("    Total entries read: %d\n", entries_read);
    printf("    Final iop->offset: %ld\n", mock_iop.offset);
   
    // 验证读取到的条目数量和 offset
    ASSERT_EQUAL(entries_read, dir_dinode->hash_table.count); // 应该读到所有有效条目
    ASSERT_EQUAL(mock_iop.offset, MAX_HASH_TABLE_SIZE);
 
    // 验证一些内容
    for(int i = 0; i < entries_read; ++i) {
        printf("      [%d] %s (ino: %lu, type: %s)\n", i, read_buffer[i].d_name, (unsigned long)read_buffer[i].d_ino, (read_buffer[i].d_type == DT_DIR ? "DIR" : "FILE"));
        // 可以添加更具体的 ASSERT 检查，但需要注意哈希表的顺序是不确定的
    }

    printf("  MixFS_dir_read multiple entries test passed.\n");
    return true;
}

// --- TEST CASE: MixFS_dir_read 空目录 ---
bool test_case_dir_read_empty(void) {
    printf("  Testing MixFS_dir_read (empty directory)...\n");

    mixfs_ino dir_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(dir_ino_addr != 0);
    mixfs_dinode_t* dir_dinode = mixfs_init_dir_inode_for_test(
        &g_mixfs_instance, dir_ino_addr, MIXFS_S_IFDIR | 0755, 0
    );
    ASSERT_NOT_NULL(dir_dinode);
    
    // 确保目录是空的 (只有 create_hashtable 初始化的内容)

    rtems_libio_t mock_iop;
    memset(&mock_iop, 0, sizeof(mock_iop));
    mock_iop.pathinfo.node_access = (void*)dir_ino_addr;
    mock_iop.offset = 0; 
    mock_iop.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

    struct dirent read_buffer[2]; 
    ssize_t bytes_read;

    printf("  Reading empty directory...\n");
    bytes_read = rtems_MixFS_dir_read(&mock_iop, read_buffer, sizeof(read_buffer));
    ASSERT_EQUAL(bytes_read, 0); // 应该返回 0 (End of Directory)
    ASSERT_EQUAL(mock_iop.offset, MAX_HASH_TABLE_SIZE); // 应该遍历到哈希表末尾

    printf("  MixFS_dir_read empty test passed.\n");
    return true;
}


// --- TEST CASE: MixFS_dir_fstat 基本场景 ---
bool test_case_dir_fstat_basic(void) {
    printf("  Testing MixFS_dir_fstat (basic)...\n");

    // 1. 创建并初始化一个目录 inode
    mixfs_ino dir_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
    ASSERT_TRUE(dir_ino_addr != 0);
    mixfs_dinode_t* dir_dinode = mixfs_init_dir_inode_for_test(
        &g_mixfs_instance, dir_ino_addr, MIXFS_S_IFDIR | 0755, 123 // owner
    );
    ASSERT_NOT_NULL(dir_dinode);

    // 2. 模拟设置一些值 (这些值通常是其他文件系统操作设置的)
    dir_dinode->inode_head.links = 2; // . and ..
    dir_dinode->inode_head.size = sizeof(HashTable_t); // Size of its hash table
    dir_dinode->inode_head.atime = 1000;
    dir_dinode->inode_head.mtime = 1010;
    dir_dinode->inode_head.ctime = 1020;
    dir_dinode->inode_head.reference_count = 5; // Simulating 5 open references

    // 3. 准备 rtems_filesystem_location_info_t 和 struct stat
    rtems_libio_t mock_iop;
    memset(&mock_iop, 0, sizeof(mock_iop));
    mock_iop.pathinfo.node_access = (void*)dir_ino_addr;
    mock_iop.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    mock_iop.pathinfo.mt_entry->fs_info = &g_mixfs_instance;


    struct stat stat_buf;
    
    // 4. 调用 MixFS_dir_fstat
    int ret = rtems_MixFS_dir_fstat(&mock_iop.pathinfo, &stat_buf);
    ASSERT_EQUAL(ret, 0); // 应该成功

    // 5. 验证 struct stat 的内容
    // buf->st_dev 验证 (假设 fs 地址为设备ID)
    ASSERT_EQUAL(stat_buf.st_dev, (dev_t)(uintptr_t)&g_mixfs_instance);
    ASSERT_EQUAL(stat_buf.st_ino, dir_ino_addr);
    ASSERT_EQUAL(stat_buf.st_mode, mixfs_to_posix_mode(MIXFS_S_IFDIR | 0755)); // 验证类型和权限
    ASSERT_EQUAL(stat_buf.st_nlink, 2);
    ASSERT_EQUAL(stat_buf.st_uid, 123);
    ASSERT_EQUAL(stat_buf.st_gid, 123); // 假设 UID=GID
    ASSERT_EQUAL(stat_buf.st_size, sizeof(HashTable_t)); // 验证大小
    ASSERT_EQUAL(stat_buf.st_blksize, MAX_BLOCK_SIZE); // 验证块大小
    // 验证 st_blocks: sizeof(mixfs_dinode_t) 向上取整到 512 字节块数
    ASSERT_EQUAL(stat_buf.st_blocks, (sizeof(mixfs_dinode_t) + 511) / 512);

    ASSERT_EQUAL(stat_buf.st_atime, 1000);
    ASSERT_EQUAL(stat_buf.st_mtime, 1010);
    ASSERT_EQUAL(stat_buf.st_ctime, 1020);

    printf("  MixFS_dir_fstat basic test passed.\n");
    return true;
}

//暂时没有错误处理
// // --- TEST CASE: MixFS_dir_fstat 失败场景 ---
// bool test_case_dir_fstat_failure(void) {
//     printf("  Testing MixFS_dir_fstat (failure scenarios)...\n");

//     struct stat stat_buf;

//     rtems_libio_t mock_iop;
//     memset(&mock_iop, 0, sizeof(mock_iop));
//     // 1. 无效的 inode 地址 (模拟未分配或越界)
//     mock_iop.pathinfo.node_access = (void*)0x0; // 模拟一个无效地址;
//     mock_iop.pathinfo.mt_entry=malloc(sizeof(rtems_filesystem_mount_table_entry_t));
//     mock_iop.pathinfo.mt_entry->fs_info = &g_mixfs_instance;

//     int ret = rtems_MixFS_dir_fstat(&mock_iop.pathinfo, &stat_buf);
//     ASSERT_EQUAL(ret, -1);
//     ASSERT_EQUAL(errno, ENOENT); // Should be ENOENT

//     // 2. 尝试 fstat 一个文件而不是目录
//     mixfs_ino file_ino_addr = mixfs_allocate_inode_for_test(&g_mixfs_instance);
//     ASSERT_TRUE(file_ino_addr != 0);
//     mixfs_finode_t* file_finode = (mixfs_finode_t*)file_ino_addr; // 这是文件 inode
//     file_finode->inode_head.mode = MIXFS_S_IFREG | 0644; // 设置为文件类型
//     mixfs_init_dir_inode_for_test(&g_mixfs_instance, file_ino_addr, MIXFS_S_IFREG | 0644, 0); // 伪初始化

//     mock_iop.pathinfo.node_access = (void*)file_ino_addr;
//     ret = rtems_MixFS_dir_fstat(&mock_iop.pathinfo, &stat_buf);
//     ASSERT_EQUAL(ret, -1);
//     ASSERT_EQUAL(errno, ENOTDIR); // Should be ENOTDIR

//     printf("  MixFS_dir_fstat failure test passed.\n");
//     return true;
// }


// --- Main Test Suite Runner ---
void mixfs_dir_ops_test(void) {
    TEST_SUITE_START("MixFS Directory Operations");

    initialize_mixfs_test_env(); // 每次测试套件开始前初始化环境

    TEST_CASE("test case dir open success",dir_open_success);
    TEST_CASE("test case dir open failure",dir_open_failure);
    TEST_CASE("test case dir read basic",dir_read_basic);
    TEST_CASE("test case dir read multiple",dir_read_multiple);
    TEST_CASE("test case dir read empty",dir_read_empty);
    TEST_CASE("test case dir fstat basic",dir_fstat_basic);
    // TEST_CASE("test case dir fstat failure",dir_fstat_failure);

    TEST_SUITE_END();
}
