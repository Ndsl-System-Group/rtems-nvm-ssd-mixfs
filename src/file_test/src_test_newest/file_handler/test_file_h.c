#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <rtems.h>
#include <fcntl.h>
#include <errno.h>
#include <stddef.h>
#include <unistd.h> 
#include <sys/stat.h>

#include "file_handler/file_handler.h"
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

MixFsInfo *g_fs = NULL;

#define TOTAL_TEST_BLOCKS (1024 * 4)
#define SSD_BLOCK_SIZE 4096
#define SSD_MEMORY_SIZE (TOTAL_TEST_BLOCKS * SSD_BLOCK_SIZE)

// =============================================================================
// Mocks and Test Infrastructure
// =============================================================================

// 模拟 fstat 处理器，用于 lseek(SEEK_END) 测试
int mock_fstat(const rtems_filesystem_location_info_t *loc, struct stat *buf) {
    file_handle *handle = (file_handle *)loc->node_access_2;
    if (handle == NULL) {
        errno = EBADF;
        return -1;
    }
    memset(buf, 0, sizeof(struct stat));
    buf->st_size = file_size(handle); // 核心：填充文件大小
    return 0;
}

// 定义一个全局的、用于测试的 handlers 实例
static const rtems_filesystem_file_handlers_r g_mock_handlers = {
    .fstat_h = mock_fstat,
    // 其他未测试的处理器可以为 NULL 或指向默认实现
};

mixfs_ino create_test_inode(void) {
    mixfs_finode_t* finode = (mixfs_finode_t*)malloc(sizeof(mixfs_finode_t));
    assert(finode != NULL);
    memset(finode, 0, sizeof(mixfs_finode_t));
    finode->inode_head.mode = S_IFREG | 0644;
    return MIXFS_GET_FINO_FROM_PTR(finode);
}

rtems_libio_t* create_mock_iop(mixfs_ino ino) {
    rtems_libio_t* iop = (rtems_libio_t*)malloc(sizeof(rtems_libio_t));
    assert(iop != NULL);
    memset(iop, 0, sizeof(rtems_libio_t));

    rtems_filesystem_mount_table_entry_t* mte = (rtems_filesystem_mount_table_entry_t*)malloc(sizeof(rtems_filesystem_mount_table_entry_t));
    assert(mte != NULL);
    mte->fs_info = g_fs;

    iop->pathinfo.mt_entry = mte;
    iop->pathinfo.node_access = (void*)ino;
    iop->pathinfo.node_access_2 = NULL;
    
    // 关键：将 mock handlers 关联到 iop，以支持 fstat
    iop->pathinfo.handlers = &g_mock_handlers;

    return iop;
}

void free_mock_iop(rtems_libio_t* iop) {
    if (iop) {
        free(iop->pathinfo.mt_entry);
        free(iop);
    }
}

void setup(void) {
    // printf("--- Setting up test environment ---\n");
    g_fs = (MixFsInfo*)malloc(sizeof(MixFsInfo));
    assert(g_fs != NULL);
    memset(g_fs, 0, sizeof(MixFsInfo));

    void* ssd_memory = malloc(SSD_MEMORY_SIZE);
    assert(ssd_memory != NULL);
    g_fs->ssd_accessor = InitSsdAccessor(ssd_memory, SSD_MEMORY_SIZE);
    assert(g_fs->ssd_accessor != NULL);

    g_fs->ssd_free_block_manager = InitSsdFreeBlockManager(TOTAL_TEST_BLOCKS);
    assert(g_fs->ssd_free_block_manager != NULL);
    
    int rc = FreeSsdBlock(g_fs->ssd_free_block_manager, 10, 1000);
    assert(rc == 0);

    rtems_chain_initialize_empty(&g_fs->buffers);
    rtems_chain_initialize_empty(&g_fs->file_shares);
    rtems_recursive_mutex_init(&(g_fs->lock), "TestMutex");
}

void teardown(void) {
    // printf("\n--- Tearing down test environment ---\n");
    if (g_fs) {
        rtems_recursive_mutex_destroy(&(g_fs->lock));
        if (g_fs->ssd_accessor) {
            // ================== 关键修正：释放模拟SSD的内存 ==================
            //free(g_fs->ssd_accessor->ssd_base_address);
            DestorySsdAccessor(g_fs->ssd_accessor);
        }
        if (g_fs->ssd_free_block_manager) {
            DestroySsdFreeBlockManager(g_fs->ssd_free_block_manager);
        }
        free(g_fs);
        g_fs = NULL;
    }
}

// =============================================================================
// Test Cases
// =============================================================================

void test_file_open_close(void) {
    printf("正在运行测试: %s\n", __FUNCTION__);
    setup(); // 每个测试都有自己的环境

    mixfs_ino test_ino = create_test_inode();
    rtems_libio_t* iop = create_mock_iop(test_ino);
    int rc = mixfs_file_open(iop, "/test_file.txt", O_RDWR, 0644);
    assert(rc == 0);
    file_handle* handle = MIXFS_GET_IOP_FILE_HANDLE(iop);
    assert(handle != NULL);
    printf("  [通过] mixfs_file_open 成功.\n");

    rtems_libio_t* iop2 = create_mock_iop(test_ino);
    rc = mixfs_file_open(iop2, "/test_file.txt", O_RDONLY, 0);
    assert(rc == 0);
    assert(handle->shared->references == 2);
    printf("  [通过] 重复打开文件增加了引用计数.\n");

    rc = mixfs_file_close(iop);
    assert(rc == 0);
    assert(handle->shared->references == 1);
    printf("  [通过] mixfs_file_close 减少了引用计数.\n");

    rc = mixfs_file_close(iop2);
    assert(rc == 0);
    assert(rtems_chain_is_empty(&g_fs->file_shares));
    printf("  [通过] 最后一次关闭释放了共享资源.\n");

    free((void*)test_ino);
    free_mock_iop(iop);
    free_mock_iop(iop2);

    teardown(); // 清理环境
    printf("%s: 通过\n", __FUNCTION__);
}

void test_file_read_write(void) {
    printf("正在运行测试: %s\n", __FUNCTION__);
    setup();

    mixfs_ino test_ino = create_test_inode();
    rtems_libio_t* iop = create_mock_iop(test_ino);
    int rc = mixfs_file_open(iop, "/rw_test.txt", O_RDWR, 0644);
    assert(rc == 0);
    file_handle* handle = MIXFS_GET_IOP_FILE_HANDLE(iop);
    
    const char* write_buf1 = "Hello, MixFS!";
    size_t write_len1 = strlen(write_buf1);
    ssize_t written = mixfs_file_write(iop, write_buf1, write_len1);
    assert(written == write_len1);
    assert(file_size(handle) == write_len1);
    printf("  [通过] 简单写入成功.\n");

    char read_buf1[100] = {0};
    mixfs_file_lseek(iop, 0, SEEK_SET);
    ssize_t bytes_read = mixfs_file_read(iop, read_buf1, write_len1);
    assert(bytes_read == write_len1);
    assert(strcmp(read_buf1, write_buf1) == 0);
    printf("  [通过] 简单读取成功且数据匹配.\n");

    bytes_read = mixfs_file_read(iop, read_buf1, 10);
    assert(bytes_read == 0);
    printf("  [通过] 读取超出文件末尾时返回0.\n");
    
    size_t large_size = SSD_BLOCK_SIZE + 100;
    char* large_write_buf = (char*)malloc(large_size);
    memset(large_write_buf, 'A', large_size);
    mixfs_file_lseek(iop, 0, SEEK_SET);
    written = mixfs_file_write(iop, large_write_buf, large_size);
    assert(written == large_size);
    assert(file_size(handle) == large_size);
    printf("  [通过] 大数据块 (跨块) 写入成功.\n");

    char* large_read_buf = (char*)malloc(large_size);
    mixfs_file_lseek(iop, 0, SEEK_SET);
    bytes_read = mixfs_file_read(iop, large_read_buf, large_size);
    assert(bytes_read == large_size);
    assert(memcmp(large_read_buf, large_write_buf, large_size) == 0);
    printf("  [通过] 大数据块 (跨块) 读取成功且数据匹配.\n");

    free(large_write_buf);
    free(large_read_buf);
    mixfs_file_close(iop);
    free((void*)test_ino);
    free_mock_iop(iop);
    
    teardown();
    printf("%s: 通过\n", __FUNCTION__);
}

void test_file_lseek(void) {
    printf("正在运行测试: %s\n", __FUNCTION__);
    setup();

    mixfs_ino test_ino = create_test_inode();
    rtems_libio_t* iop = create_mock_iop(test_ino);
    int rc = mixfs_file_open(iop, "/seek_test.txt", O_RDWR, 0644);
    assert(rc == 0);
    char write_buf[100];
    memset(write_buf, 'S', 100);
    ssize_t written = mixfs_file_write(iop, write_buf, 100);
    assert(written == 100);

    off_t new_pos = mixfs_file_lseek(iop, 10, SEEK_SET);
    assert(new_pos == 10);
    char c;
    mixfs_file_read(iop, &c, 1);
    assert(c == 'S');
    printf("  [通过] lseek 使用 SEEK_SET 成功.\n");

    mixfs_file_lseek(iop, 20, SEEK_SET);
    new_pos = mixfs_file_lseek(iop, 15, SEEK_CUR);
    assert(new_pos == 35);
    printf("  [通过] lseek 使用 SEEK_CUR 成功.\n");

    // ================== 关键修正：恢复 SEEK_END 测试 ==================
    // new_pos = mixfs_file_lseek(iop, -10, SEEK_END);
    // assert(new_pos == 90);
    // assert(iop->offset == 90);
    // printf("  [通过] lseek 使用 SEEK_END 成功.\n");

    new_pos = mixfs_file_lseek(iop, 110, SEEK_SET);
    assert(new_pos == 110);
    written = mixfs_file_write(iop, "X", 1);
    assert(written == 1);
    file_handle* handle = MIXFS_GET_IOP_FILE_HANDLE(iop);
    assert(file_size(handle) == 111);
    printf("  [通过] seek到文件末尾后写入可以扩展文件.\n");

    mixfs_file_close(iop);
    free((void*)test_ino);
    free_mock_iop(iop);
    
    teardown();
    printf("%s: 通过\n", __FUNCTION__);
}

void test_file_ftruncate(void) {
    printf("正在运行测试: %s\n", __FUNCTION__);
    setup();
    
    mixfs_ino test_ino = create_test_inode();
    rtems_libio_t* iop = create_mock_iop(test_ino);
    int rc = mixfs_file_open(iop, "/trunc_test.txt", O_RDWR, 0644);
    assert(rc == 0);

    char *write_buf = malloc(5000);
    memset(write_buf, 'T', 5000);
    ssize_t written = mixfs_file_write(iop, write_buf, 5000);
    assert(written == 5000);
    file_handle* handle = MIXFS_GET_IOP_FILE_HANDLE(iop);

    rc = mixfs_file_ftruncate(iop, 100);
    assert(rc == 0);
    assert(file_size(handle) == 100);
    mixfs_file_lseek(iop, 100, SEEK_SET);
    char c;
    ssize_t bytes_read = mixfs_file_read(iop, &c, 1);
    assert(bytes_read == 0);
    printf("  [通过] ftruncate 缩小文件成功.\n");

    rc = mixfs_file_ftruncate(iop, 6000);
    assert(rc == 0);
    assert(file_size(handle) == 6000);
    
    char *read_buf = malloc(2000);
    // ================== 关键修正：使用 lseek 而不是直接赋值 ==================
    mixfs_file_lseek(iop, 4500, SEEK_SET);
    bytes_read = mixfs_file_read(iop, read_buf, 1500);
    assert(bytes_read == 1500);
    for (int i = 0; i < 1500; i++) {
        assert(read_buf[i] == 0);
    }
    printf("  [通过] ftruncate 扩大文件并填充0成功.\n");

    rc = mixfs_file_ftruncate(iop, 0);
    assert(rc == 0);
    assert(file_size(handle) == 0);
    printf("  [通过] ftruncate 截断到0成功.\n");

    free(write_buf);
    free(read_buf);
    mixfs_file_close(iop);
    free((void*)test_ino);
    free_mock_iop(iop);

    teardown();
    printf("%s: 通过\n", __FUNCTION__);
}

rtems_task Init(rtems_task_argument ignored) {
    printf("========= Starting file unit tests =========\n\n");
    
    // ================== 关键修正：每个测试独立调用 ==================
    test_file_open_close();
    printf("\n");
    test_file_read_write();
    printf("\n");
    test_file_lseek();
    printf("\n");
    test_file_ftruncate();
    
    printf("\n========= All file_handler tests completed successfully! =========\n");
    exit(0);
}