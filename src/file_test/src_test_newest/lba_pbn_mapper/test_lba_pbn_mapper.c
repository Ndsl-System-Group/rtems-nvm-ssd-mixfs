#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <rtems.h>
#include <errno.h>

// 包含我们要测试的模块的头文件
#include "lba_pbn_mapper/lba_pbn_mapper.h"
#include "mixfs/mixfs.h"

// 包含依赖项的真实头文件
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

// 定义测试常量
#define TOTAL_TEST_BLOCKS 256
#define SSD_BLOCK_SIZE 4096
#define SSD_MEMORY_SIZE (TOTAL_TEST_BLOCKS * SSD_BLOCK_SIZE)

// 测试用的全局文件系统信息结构体
static MixFsInfo* g_fs = NULL;

// =============================================================================
// 测试环境搭建 (Setup) 与销毁 (Teardown)
// =============================================================================

void setup(void) {
    // printf("--- 测试环境搭建 ---\n");
    g_fs = (MixFsInfo*) malloc(sizeof(MixFsInfo));
    assert(g_fs != NULL);
    memset(g_fs, 0, sizeof(MixFsInfo));
    
    // 1. 初始化 SsdAccessor (使用内存模拟)
    g_fs->ssd_accessor = InitSsdAccessor(NULL, SSD_MEMORY_SIZE);
    assert(g_fs->ssd_accessor != NULL);

    // 2. 初始化 SsdFreeBlockManager
    g_fs->ssd_free_block_manager = InitSsdFreeBlockManager(TOTAL_TEST_BLOCKS);
    assert(g_fs->ssd_free_block_manager != NULL);
    // 释放所有块，使其可用 (从块号1开始，因为 PBN 0 通常被视为无效)
    int rc = FreeSsdBlock(g_fs->ssd_free_block_manager, 1, TOTAL_TEST_BLOCKS - 10);
    assert(rc == 0);
    //assert(g_fs->ssd_free_block_manager->ssd_free_block_num == TOTAL_TEST_BLOCKS-1);

    // 3. 初始化 LbaPbnMap
    g_fs->lba_pbn_map = InitLbaPbnMap(TOTAL_TEST_BLOCKS);
    assert(g_fs->lba_pbn_map != NULL);
}

void teardown(void) {
    // printf("--- 测试环境销毁 ---\n\n");
    if (g_fs) {
        if (g_fs->lba_pbn_map) {
            DestroyLbaPbnMap(g_fs->lba_pbn_map);
            g_fs->lba_pbn_map = NULL;
        }
        if (g_fs->ssd_accessor) {
            DestorySsdAccessor(g_fs->ssd_accessor);
            g_fs->ssd_accessor = NULL;
        }
        if (g_fs->ssd_free_block_manager) {
            DestroySsdFreeBlockManager(g_fs->ssd_free_block_manager);
            g_fs->ssd_free_block_manager = NULL;
        }
        free(g_fs);
        g_fs = NULL;
    }
}
//注意一定顺序销毁！！！！！！！！！！！！！！！！！！！！！！！！！！！！！！！！
// 辅助函数，检查缓冲区是否全为特定字节
bool is_buffer_filled_with(const void* buffer, int value) {
    const unsigned char* buf = (const unsigned char*)buffer;
    for (size_t i = 0; i < SSD_BLOCK_SIZE; ++i) {
        if (buf[i] != (unsigned char)value) {
            return false;
        }
    }
    return true;
}

// =============================================================================
// 测试用例
// =============================================================================

void test_init_and_destroy(void) {
    printf("正在运行测试: test_init_and_destroy\n");
    setup();
    // Setup本身已经调用了 Init，所以我们检查其结果
    assert(g_fs->lba_pbn_map != NULL);
    assert(g_fs->lba_pbn_map->table_size == TOTAL_TEST_BLOCKS);
    assert(g_fs->lba_pbn_map->mapping_table != NULL);
    // 检查映射表是否被正确清零
    for (uint32_t i = 0; i < TOTAL_TEST_BLOCKS; ++i) {
        assert(g_fs->lba_pbn_map->mapping_table[i].pbn == 0);
    }
    teardown();
    // Teardown 调用了 Destroy，这里主要测试不发生崩溃
    printf("通过\n");
}

void test_read_unwritten_lba(void) {
    printf("正在运行测试: test_read_unwritten_lba\n");
    setup();

    uint32_t test_lba = 100;
    char read_buffer[SSD_BLOCK_SIZE];
    // 用非零值填充，以确保 Read 函数确实修改了它
    memset(read_buffer, 0xFF, SSD_BLOCK_SIZE);

    // 读取一个从未写入过的 LBA
    int rc = LbaPbnMap_Read(g_fs, test_lba, read_buffer);
    assert(rc == 0);

    // 验证返回的缓冲区是否全为0 (空洞读)
    assert(is_buffer_filled_with(read_buffer, 0) == true);

    teardown();
    printf("通过\n");
}

void test_first_write_and_read_back(void) {
    printf("正在运行测试: test_first_write_and_read_back\n");
    setup();

    uint32_t test_lba = 50;
    char write_buffer[SSD_BLOCK_SIZE];
    char read_buffer[SSD_BLOCK_SIZE];
    memset(write_buffer, 'A', SSD_BLOCK_SIZE);

    uint32_t free_blocks_before = g_fs->ssd_free_block_manager->ssd_free_block_num;

    // 1. 首次写入 LBA
    int rc = LbaPbnMap_Write(g_fs, test_lba, write_buffer);
    assert(rc == 0);
    
    // 2. 验证资源消耗
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == free_blocks_before - 1);

    // 3. 验证映射表已被更新
    pbn_t first_pbn = g_fs->lba_pbn_map->mapping_table[test_lba].pbn;
    assert(first_pbn > 0); // 必须映射到一个有效的物理块

    // 4. 读取回来
    rc = LbaPbnMap_Read(g_fs, test_lba, read_buffer);
    assert(rc == 0);

    // 5. 验证数据一致性
    assert(memcmp(write_buffer, read_buffer, SSD_BLOCK_SIZE) == 0);

    teardown();
    printf("通过\n");
}

void test_overwrite_lba_append_only_logic(void) {
    printf("正在运行测试: test_overwrite_lba_append_only_logic\n");
    setup();

    uint32_t test_lba = 75;
    char write_buffer1[SSD_BLOCK_SIZE];
    char write_buffer2[SSD_BLOCK_SIZE];
    char read_buffer[SSD_BLOCK_SIZE];
    memset(write_buffer1, 'B', SSD_BLOCK_SIZE);
    memset(write_buffer2, 'C', SSD_BLOCK_SIZE);

    // 1. 第一次写入
    int rc = LbaPbnMap_Write(g_fs, test_lba, write_buffer1);
    assert(rc == 0);
    pbn_t first_pbn = g_fs->lba_pbn_map->mapping_table[test_lba].pbn;
    assert(first_pbn > 0);
    uint32_t free_blocks_after_first_write = g_fs->ssd_free_block_manager->ssd_free_block_num;

    // 2. 第二次写入 (覆盖)
    rc = LbaPbnMap_Write(g_fs, test_lba, write_buffer2);
    assert(rc == 0);

    // 3. 验证核心的 "写时追加/复制" 逻辑
    pbn_t second_pbn = g_fs->lba_pbn_map->mapping_table[test_lba].pbn;
    assert(second_pbn > 0);
    assert(second_pbn != first_pbn); // 关键断言：LBA 必须映射到一个【新的】PBN

    // 4. 验证资源管理
    // 消耗了一个新块，释放了一个旧块，所以空闲块总数应该不变
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == free_blocks_after_first_write);

    // 5. 读取回来，验证内容是第二次写入的数据
    rc = LbaPbnMap_Read(g_fs, test_lba, read_buffer);
    assert(rc == 0);
    assert(memcmp(write_buffer2, read_buffer, SSD_BLOCK_SIZE) == 0);
    
    teardown();
    printf("通过\n");
}

void test_lba_out_of_bounds(void) {
    printf("正在运行测试: test_lba_out_of_bounds\n");
    setup();

    uint32_t invalid_lba = TOTAL_TEST_BLOCKS; // LBA 范围是 0 到 TOTAL_TEST_BLOCKS - 1
    char buffer[SSD_BLOCK_SIZE];

    // 1. 测试读取越界
    int rc = LbaPbnMap_Read(g_fs, invalid_lba, buffer);
    assert(rc == -EINVAL);

    // 2. 测试写入越界
    rc = LbaPbnMap_Write(g_fs, invalid_lba, buffer);
    assert(rc == -EINVAL);
    
    teardown();
    printf("通过\n");
}

rtems_task Init(rtems_task_argument ignored) {
    printf("========= Starting lba_pbn_mapper unit tests =========\n\n");

    //setup();
    
    test_init_and_destroy();
    test_read_unwritten_lba();
    test_first_write_and_read_back();
    test_overwrite_lba_append_only_logic();
    test_lba_out_of_bounds();

    //teardown();

    printf("\n========= All tests passed! =========\n");

    //exit(0);
}