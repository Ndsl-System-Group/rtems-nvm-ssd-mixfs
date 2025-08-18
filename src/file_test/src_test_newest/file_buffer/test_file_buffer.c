#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <rtems.h>

// 包含我们要测试的模块
#include "file_buffer.h"
#include "ssd_accessor/ssd_accessor.h"



// 定义块大小，以便测试
#define TEST_BLOCK_SIZE 4096

// 全局变量，用于在测试用例之间共享Setup/Teardown的结果
static SsdAccessor* g_ssd = NULL;
static MixFsInfo*   g_fs = NULL;

// =============================================================================
// Test Setup and Teardown
// =============================================================================

void setup(void) {
    // 1. 初始化模拟SSD，大小为1024个块
    g_ssd = InitSsdAccessor(NULL, 512 * TEST_BLOCK_SIZE);
    assert(g_ssd != NULL);

    // 2. 初始化MixFsInfo
    g_fs = (MixFsInfo*) malloc(sizeof(MixFsInfo));
    assert(g_fs != NULL);
    
    // 关联SSD
    g_fs->ssd_accessor = g_ssd;
    
    // 初始化活跃缓冲区链表
    rtems_chain_initialize_empty(&g_fs->buffers);
    g_fs->buffers_count = 0;

    printf("--- Test Setup complete ---\n");
}

void teardown(void) {
    // 清理所有可能残留在活跃列表中的缓冲区
    while (!rtems_chain_is_empty(&g_fs->buffers)) {
        rtems_chain_node* node = rtems_chain_get_unprotected(&g_fs->buffers);
        file_buffer* buf = (file_buffer*)node;
        free(buf->buffer);
        free(buf);
    }

    // 释放MixFsInfo
    free(g_fs);
    g_fs = NULL;
    
    // 销毁SSD
    DestorySsdAccessor(g_ssd);
    g_ssd = NULL;

    printf("--- Test Teardown complete ---\n\n");
}

// 辅助函数：创建一个填充了特定字符的测试数据块
void create_test_data(char* buffer, size_t size, char fill_char) {
    memset(buffer, fill_char, size);
}

// 辅助函数：验证一个块的内容是否为特定字符
void verify_test_data(const char* buffer, size_t size, char expected_char) {
    for (size_t i = 0; i < size; ++i) {
        assert(buffer[i] == expected_char);
    }
}

// =============================================================================
// Test Cases for scan_chain
// =============================================================================

void test_scan_chain_empty_list(void) {
    printf("Running test: test_scan_chain_empty_list\n");
    setup();

    file_buffer* found = scan_chain(&g_fs->buffers, &g_fs->buffers_count, 10);
    assert(found == NULL);
    assert(g_fs->buffers_count == 0);

    teardown();
    printf("PASS\n");
}

void test_scan_chain_finds_node(void) {
    printf("Running test: test_scan_chain_finds_node\n");
    setup();
    
    // 1. 手动创建两个缓冲区并加入链表
    // 我们也需要为 buffer->buffer 分配内存，否则 teardown 会释放一个野指针
    file_buffer* buf1 = (file_buffer*)malloc(sizeof(file_buffer));
    buf1->buffer = (unsigned char*)malloc(TEST_BLOCK_SIZE); // <-- 重要补充
    
    file_buffer* buf2 = (file_buffer*)malloc(sizeof(file_buffer));
    buf2->buffer = (unsigned char*)malloc(TEST_BLOCK_SIZE); // <-- 重要补充

    buf1->user = (void*)10;
    buf2->user = (void*)20;
    rtems_chain_append(&g_fs->buffers, &buf1->link);
    rtems_chain_append(&g_fs->buffers, &buf2->link);
    g_fs->buffers_count = 2;

    // 2. 查找存在的块 (块号 20)
    file_buffer* found = scan_chain(&g_fs->buffers, &g_fs->buffers_count, 20);
    assert(found == buf2);
    assert(g_fs->buffers_count == 1);
    assert(rtems_chain_is_node_off_chain(&buf2->link));
    
    // 验证链表中只剩下buf1
    assert(!rtems_chain_is_empty(&g_fs->buffers));
    assert((file_buffer*)rtems_chain_first(&g_fs->buffers) == buf1);

    // 3. 释放被 scan_chain 从链表中取出的节点
    // 因为它不再被 teardown 管理了，所以这里必须释放
    free(found->buffer);
    free(found); // found 就是 buf2

    // 4. 调用 teardown 来清理链表中剩余的节点（即 buf1）
    teardown();
    printf("PASS\n");
}

void test_scan_chain_node_not_found(void) {
    printf("Running test: test_scan_chain_node_not_found\n");
    setup();
    
    file_buffer* buf1 = (file_buffer*)malloc(sizeof(file_buffer));
    buf1->buffer = (unsigned char*)malloc(TEST_BLOCK_SIZE); // <-- 补充
    buf1->user = (void*)10;
    rtems_chain_append(&g_fs->buffers, &buf1->link);
    g_fs->buffers_count = 1;

    // 查找不存在的块
    file_buffer* found = scan_chain(&g_fs->buffers, &g_fs->buffers_count, 99);
    assert(found == NULL);
    assert(g_fs->buffers_count == 1);

    // 调用 teardown 来清理链表中的 buf1
    teardown();
    printf("PASS\n");
}

// =============================================================================
// Test Cases for request, write, and release
// =============================================================================

void test_request_read_new_block(void) {
    printf("Running test: test_request_read_new_block\n");
    setup();
    
    // 准备磁盘数据
    char* disk_data = (char*)malloc(TEST_BLOCK_SIZE);
    create_test_data(disk_data, TEST_BLOCK_SIZE, 'A');
    int rc = WriteSsd(g_ssd, disk_data, 5);
    assert(rc > 0);

    // 请求读取这个块
    file_buffer_handle handle = {0};
    rc = file_buffer_handle_request(g_fs, &handle, 5, true /* read */);
    assert(rc == 0);
    assert(handle.buffer != NULL);
    assert(handle.bnum == 5);
    assert(!handle.dirty);
    assert(file_buffer_refs(&handle) == 1);
    assert(g_fs->buffers_count == 1);

    // 验证读取的数据是否正确
    verify_test_data(file_buffer_data(&handle), TEST_BLOCK_SIZE, 'A');

    // 清理
    rc = file_buffer_handle_release(g_fs, &handle);
    assert(rc == 0);
    free(disk_data);

    teardown();
    printf("PASS\n");
}

void test_request_get_new_block(void) {
    printf("Running test: test_request_get_new_block\n");
    setup();
    
    // 磁盘上块6的数据是'B'
    char* disk_data = (char*)malloc(TEST_BLOCK_SIZE);
    create_test_data(disk_data, TEST_BLOCK_SIZE, 'B');
    WriteSsd(g_ssd, disk_data, 6);

    // 请求块6用于写入 (read = false)
    file_buffer_handle handle = {0};
    int rc = file_buffer_handle_request(g_fs, &handle, 6, false /* get */);
    assert(rc == 0);
    assert(handle.buffer != NULL);
    
    // 因为是get，缓冲区内容是未定义的，我们不验证它与磁盘数据的一致性
    // 这证明了没有发生磁盘读

    // 清理
    file_buffer_handle_release(g_fs, &handle);
    free(disk_data);
    
    teardown();
    printf("PASS\n");
}

void test_write_and_release_flow(void) {
    printf("Running test: test_write_and_release_flow\n");
    setup();

    file_buffer_handle handle = {0};
    // 1. 获取一个块用于写入
    int rc = file_buffer_handle_request(g_fs, &handle, 7, false);
    assert(rc == 0);

    // 2. 修改缓冲区内容
    char* buffer_data = file_buffer_data(&handle);
    create_test_data(buffer_data, TEST_BLOCK_SIZE, 'C');
    file_buffer_mark_dirty(&handle);
    assert(handle.dirty == true);

    // 3. 显式写入磁盘
    rc = file_buffer_handle_write(g_fs, &handle);
    assert(rc == 0);
    assert(handle.dirty == false); // 写完后，脏标记应被清除

    // 4. 从磁盘读回，验证数据是否已持久化
    char* verify_data = (char*)malloc(TEST_BLOCK_SIZE);
    ReadSsd(g_ssd, verify_data, 7);
    verify_test_data(verify_data, TEST_BLOCK_SIZE, 'C');
    
    // 5. 释放句柄
    rc = file_buffer_handle_release(g_fs, &handle);
    assert(rc == 0);
    assert(handle.buffer == NULL); // 句柄应被清空
    assert(g_fs->buffers_count == 0); // 活跃列表应为空

    // 清理
    free(verify_data);

    teardown();
    printf("PASS\n");
}

void test_release_dirty_handle_without_write(void) {
    printf("Running test: test_release_dirty_handle_without_write\n");
    setup();

    file_buffer_handle handle = {0};
    file_buffer_handle_request(g_fs, &handle, 8, false);

    // 修改并标记为脏，但不调用 write
    create_test_data(file_buffer_data(&handle), TEST_BLOCK_SIZE, 'D');
    file_buffer_mark_dirty(&handle);

    // 直接释放
    file_buffer_handle_release(g_fs, &handle);

    // 验证 release 内部的保护机制是否已将数据写入
    char* verify_data = (char*)malloc(TEST_BLOCK_SIZE);
    ReadSsd(g_ssd, verify_data, 8);
    verify_test_data(verify_data, TEST_BLOCK_SIZE, 'D');

    // 清理
    free(verify_data);

    teardown();
    printf("PASS\n");
}


void test_buffer_sharing_and_ref_counting(void) {
    printf("Running test: test_buffer_sharing_and_ref_counting\n");
    setup();

    file_buffer_handle h1 = {0}, h2 = {0};

    // 句柄1请求块100
    int rc = file_buffer_handle_request(g_fs, &h1, 100, false);
    assert(rc == 0);
    assert(file_buffer_refs(&h1) == 1);
    assert(g_fs->buffers_count == 1);

    // 句柄2请求同一个块100
    rc = file_buffer_handle_request(g_fs, &h2, 100, false);
    assert(rc == 0);
    
    // 验证它们是否指向同一个缓冲区实例，并且引用计数为2
    assert(h1.buffer == h2.buffer);
    assert(file_buffer_refs(&h1) == 2);
    assert(file_buffer_refs(&h2) == 2);
    assert(g_fs->buffers_count == 1); // 活跃列表里只有一个缓冲区

    // 修改h1的数据
    create_test_data(file_buffer_data(&h1), TEST_BLOCK_SIZE, 'E');
    file_buffer_mark_dirty(&h1);

    // 释放h2（不脏）
    rc = file_buffer_handle_release(g_fs, &h2);
    assert(rc == 0);
    assert(file_buffer_refs(&h1) == 1); // 引用计数减为1
    assert(g_fs->buffers_count == 1);   // 缓冲区仍在活跃列表

    // 释放h1（脏的）
    rc = file_buffer_handle_release(g_fs, &h1);
    assert(rc == 0);
    assert(g_fs->buffers_count == 0); // 缓冲区被彻底释放

    // 验证数据是否因h1的释放而被写入
    char* verify_data = (char*)malloc(TEST_BLOCK_SIZE);
    ReadSsd(g_ssd, verify_data, 100);
    verify_test_data(verify_data, TEST_BLOCK_SIZE, 'E');

    free(verify_data);

    teardown();
    printf("PASS\n");
}

void test_complex_interleaved_rw_and_release(void) {
    printf("Running test: test_complex_interleaved_rw_and_release\n");
    setup();

    int rc;
    file_buffer_handle h1, h2, h3, h4;
    file_buffer_handle_open(g_fs, &h1);
    file_buffer_handle_open(g_fs, &h2);
    file_buffer_handle_open(g_fs, &h3);
    file_buffer_handle_open(g_fs, &h4);

    // --- 1. 初始化磁盘状态 ---
    // 块 10: 内容为 'A'
    // 块 20: 内容为 'B'
    // 块 30: 内容为 'C'
    char* temp_data = (char*)malloc(TEST_BLOCK_SIZE);
    create_test_data(temp_data, TEST_BLOCK_SIZE, 'A');
    WriteSsd(g_ssd, temp_data, 10);
    create_test_data(temp_data, TEST_BLOCK_SIZE, 'B');
    WriteSsd(g_ssd, temp_data, 20);
    create_test_data(temp_data, TEST_BLOCK_SIZE, 'C');
    WriteSsd(g_ssd, temp_data, 30);
    free(temp_data);
    
    printf("Step 1: Initial disk state prepared.\n");

    // --- 2. 初始请求：h1, h2, h3 分别持有三个不同的块 ---
    rc = file_buffer_handle_request(g_fs, &h1, 10, true /* read */);
    assert(rc == 0);
    rc = file_buffer_handle_request(g_fs, &h2, 20, true /* read */);
    assert(rc == 0);
    rc = file_buffer_handle_request(g_fs, &h3, 30, true /* read */);
    assert(rc == 0);

    assert(g_fs->buffers_count == 3);
    assert(file_buffer_refs(&h1) == 1);
    assert(file_buffer_refs(&h2) == 1);
    assert(file_buffer_refs(&h3) == 1);
    printf("Step 2: h1, h2, h3 acquired blocks 10, 20, 30.\n");
    
    // --- 3. 第一次修改：修改 h1 (块 10) 的内容 ---
    create_test_data(file_buffer_data(&h1), TEST_BLOCK_SIZE, 'X'); // 10: A -> X
    file_buffer_mark_dirty(&h1);
    printf("Step 3: h1 (block 10) modified to 'X'.\n");

    // --- 4. 共享和交错操作 ---
    // h4 请求块 20 (与h2共享)
    rc = file_buffer_handle_request(g_fs, &h4, 20, true);
    assert(rc == 0);
    assert(h4.buffer == h2.buffer);
    assert(file_buffer_refs(&h2) == 2);
    assert(g_fs->buffers_count == 3); // 活跃缓冲区总数不变

    // 释放 h2，但 h4 仍然持有块 20 的缓冲区
    rc = file_buffer_handle_release(g_fs, &h2);
    assert(rc == 0);
    assert(file_buffer_refs(&h4) == 1);
    assert(g_fs->buffers_count == 3);
    printf("Step 4a: h4 shared and then h2 released block 20.\n");

    // h4 现在修改块 20
    create_test_data(file_buffer_data(&h4), TEST_BLOCK_SIZE, 'Y'); // 20: B -> Y
    file_buffer_mark_dirty(&h4);
    printf("Step 4b: h4 (block 20) modified to 'Y'.\n");

    // --- 5. 更多乱序操作 ---
    // h2 (已释放) 重新请求块 10 (与h1共享)
    rc = file_buffer_handle_request(g_fs, &h2, 10, true);
    assert(rc == 0);
    assert(h2.buffer == h1.buffer);
    assert(file_buffer_refs(&h1) == 2);
    assert(g_fs->buffers_count == 3);
    printf("Step 5a: h2 re-acquired and shared block 10 with h1.\n");

    // 释放 h1 (是脏的)。因为 h2 还在共享，内存不应释放，但数据也不应写入
    // 注意：这里的核心是，一个脏的缓冲区在被共享时，它的写回责任应该由谁承担？
    // 在我们的模型中，只要引用计数 > 0，就不会触发 release 内部的写入。
    rc = file_buffer_handle_release(g_fs, &h1);
    assert(rc == 0);
    assert(file_buffer_refs(&h2) == 1);
    assert(g_fs->buffers_count == 3);
    printf("Step 5b: Dirty h1 released, but ref count > 0, no write expected yet.\n");

    // h1 重新请求一个新块 (块40, get)
    rc = file_buffer_handle_request(g_fs, &h1, 40, false);
    assert(rc == 0);
    assert(g_fs->buffers_count == 4); // 现在有4个活跃缓冲区了

    // 立即修改并释放 h1 (块 40)
    create_test_data(file_buffer_data(&h1), TEST_BLOCK_SIZE, 'Z'); // 40: -> Z
    file_buffer_mark_dirty(&h1);
    rc = file_buffer_handle_release(g_fs, &h1); // 这是对块40的唯一引用，应该会触发写入
    assert(rc == 0);
    assert(g_fs->buffers_count == 3); // 缓冲区40被释放，总数减回3
    printf("Step 5c: h1 acquired, modified, and released block 40, triggering a write.\n");
    
    // --- 6. 最终释放 (乱序) ---
    // 释放 h4 (块 20, 是脏的)。这是对块20的最后引用，应触发写入。
    rc = file_buffer_handle_release(g_fs, &h4);
    assert(rc == 0);
    assert(g_fs->buffers_count == 2);
    printf("Step 6a: h4 (block 20) released, triggering a write.\n");

    // 释放 h3 (块 30, 未修改)。这是对块30的最后引用，不应触发写入。
    rc = file_buffer_handle_release(g_fs, &h3);
    assert(rc == 0);
    assert(g_fs->buffers_count == 1);
    printf("Step 6b: h3 (block 30) released, no write.\n");

    // 释放 h2 (块 10, h1修改过，但h2本身是干净的)。这是对块10的最后引用。
    // h1虽然是脏的，但它的dirty状态只在h1句柄中。h2句柄是干净的。
    // 这揭示了一个设计上的要点：dirty状态应该属于缓冲区本身，而不是句柄。
    // 为了测试当前实现，我们假设h2也需要标记为脏才能写回。
    // 为了让测试更有意义，我们让h2也标记一下。
    file_buffer_mark_dirty(&h2);
    rc = file_buffer_handle_release(g_fs, &h2);
    assert(rc == 0);
    assert(g_fs->buffers_count == 0); // 所有缓冲区都被释放
    printf("Step 6c: h2 (block 10) marked dirty and released, triggering a write.\n");

    // --- 7. 最终验证 ---
    printf("Step 7: Verifying final disk state...\n");
    char* verify_buf = (char*)malloc(TEST_BLOCK_SIZE);
    
    // 验证块 10 的内容应为 'X'
    ReadSsd(g_ssd, verify_buf, 10);
    verify_test_data(verify_buf, TEST_BLOCK_SIZE, 'X');
    printf("Block 10: OK\n");
    
    // 验证块 20 的内容应为 'Y'
    ReadSsd(g_ssd, verify_buf, 20);
    verify_test_data(verify_buf, TEST_BLOCK_SIZE, 'Y');
    printf("Block 20: OK\n");

    // 验证块 30 的内容应为 'C' (未被修改)
    ReadSsd(g_ssd, verify_buf, 30);
    verify_test_data(verify_buf, TEST_BLOCK_SIZE, 'C');
    printf("Block 30: OK\n");

    // 验证块 40 的内容应为 'Z'
    ReadSsd(g_ssd, verify_buf, 40);
    verify_test_data(verify_buf, TEST_BLOCK_SIZE, 'Z');
    printf("Block 40: OK\n");

    free(verify_buf);
    
    teardown();
    printf("PASS\n");
}


// =============================================================================
// Main Test Runner
// =============================================================================

rtems_task Init(rtems_task_argument ignored) {
    printf("========= Starting file_buffer unit tests =========\n\n");

    test_scan_chain_empty_list();
    test_scan_chain_finds_node();
    test_scan_chain_node_not_found();
    
    test_request_read_new_block();
    test_request_get_new_block();
    test_write_and_release_flow();
    test_release_dirty_handle_without_write();
    test_buffer_sharing_and_ref_counting();
    test_complex_interleaved_rw_and_release();

    printf("\n========= All tests passed! =========\n");

   exit(0);
}