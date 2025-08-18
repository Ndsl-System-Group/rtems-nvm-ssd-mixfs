#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <rtems.h>

// 包含我们要测试的模块的头文件
#include "file_block/file_block.h" 
#include "node/inode.h" 

// 包含依赖项的真实头文件
#include "ssd_free_block_manager/ssd_free_block_manager.h"

// 如果常量未在公共头文件中定义，则在此处定义
#define kSsdBlockSize 4096

// 模拟 NVM 分配器
#define nvm_malloc(size) malloc(size)
#define nvm_free(ptr) free(ptr)

// 测试用的全局变量
static MixFsInfo* g_fs = NULL;
#define TOTAL_TEST_BLOCKS 1024

// 辅助函数：创建一个新的、空的用于测试的文件inode
mixfs_ino create_test_inode(void) {
    mixfs_finode_t* finode = (mixfs_finode_t*)nvm_malloc(sizeof(mixfs_finode_t));
    assert(finode != NULL);
    memset(finode, 0, sizeof(mixfs_finode_t));
    return MIXFS_GET_FINO_FROM_PTR(finode);
}

// =============================================================================
// 测试环境搭建 (Setup) 与销毁 (Teardown)
// =============================================================================

void setup(void) {
    // printf("--- 测试环境搭建 ---\n");
    g_fs = (MixFsInfo*) malloc(sizeof(MixFsInfo));
    assert(g_fs != NULL);
    memset(g_fs, 0, sizeof(MixFsInfo));
    
    g_fs->ssd_free_block_manager = InitSsdFreeBlockManager(TOTAL_TEST_BLOCKS);
    assert(g_fs->ssd_free_block_manager != NULL);

    int rc = FreeSsdBlock(g_fs->ssd_free_block_manager, 10, 1000);
    assert(rc == 0);
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == 1000);
}

void teardown(void) {
    // printf("--- 测试环境销毁 ---\n\n");
    if (g_fs->ssd_free_block_manager) {
        DestroySsdFreeBlockManager(g_fs->ssd_free_block_manager);
    }
    free(g_fs);
    g_fs = NULL;
}

// =============================================================================
// 测试用例
// =============================================================================

void test_map_open_and_close_new_arch(void) {
    printf("正在运行测试: test_map_open_and_close_new_arch\n");
    setup();

    // 1. 创建一个带有一些初始大小元数据的inode
    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    finode->inode_head.block_count = 5;
    finode->inode_head.block_offset = 1234;

    // 2. 打开块映射
    mixfs_file_block_map map;
    int rc = mixfs_file_block_map_open(g_fs, ino, &map);
    assert(rc == 0);

    // 3. 验证 open 是否正确关联了 inode，并且不依赖 map->size
    assert(map.ino == ino);
    assert(map.dirty == false);
    // 通过宏直接读取 inode 数据进行验证
    assert(mixfs_file_block_map_count(&map) == 5);
    assert(mixfs_file_block_map_size_offset(&map) == 1234);

    // 4. close 不再写回数据，只进行清理
    rc = mixfs_file_block_map_close(g_fs, &map);
    assert(rc == 0);

    // 5. 验证 inode 数据没有改变，并且 map 被标记为无效
    assert(finode->inode_head.block_count == 5);
    assert(finode->inode_head.block_offset == 1234);
    assert(map.ino == (mixfs_ino)-1); 

    nvm_free(finode);
    teardown();
    printf("通过\n");
}

void test_map_grow_simple(void) {
    printf("正在运行测试: test_map_grow_simple\n");
    setup();

    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    mixfs_file_block_map map;
    mixfs_file_block_map_open(g_fs, ino, &map);

    assert(mixfs_file_block_map_count(&map) == 0);
    uint32_t initial_free_blocks = g_fs->ssd_free_block_manager->ssd_free_block_num;

    // 将文件增长3个块
    mixfs_file_block_no new_block;
    int rc = mixfs_file_block_map_grow(g_fs, &map, 3, &new_block);
    assert(rc == 0);

    // 验证 map 的状态 (通过宏读取 inode)
    assert(map.dirty == true);
    assert(mixfs_file_block_map_count(&map) == 3);
    assert(mixfs_file_block_map_size_offset(&map) == 0);
    assert(new_block > 0);

    // 验证 inode 是否被实时更新
    assert(finode->inode_head.block_count == 3);
    assert(finode->inode_head.block_offset == 0);

    // 验证资源管理器的状态
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == initial_free_blocks - 3);
    
    // 验证映射表是否正确写入
    assert(finode->data.mapping_table[0] == new_block);
    assert(finode->data.mapping_table[1] == new_block + 1);
    assert(finode->data.mapping_table[2] == new_block + 2);

    mixfs_file_block_map_close(g_fs, &map); // 清理
    nvm_free(finode);
    teardown();
    printf("通过\n");
}

void test_map_grow_across_inode_boundary(void) {
    printf("正在运行测试: test_map_grow_across_inode_boundary\n");
    setup();
    
    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    mixfs_file_block_map map;
    mixfs_file_block_map_open(g_fs, ino, &map);

    // 1. 填满第一个inode的映射表
    int rc = mixfs_file_block_map_grow(g_fs, &map, FIRST_FINODE_TABLE_SIZE, NULL);
    assert(rc == 0);
    assert(mixfs_file_block_map_count(&map) == FIRST_FINODE_TABLE_SIZE);
    assert(finode->inode_head.block_count == FIRST_FINODE_TABLE_SIZE);

    // 2. 再增长一个块，强制创建一个扩展节点 (finode_b)
    rc = mixfs_file_block_map_grow(g_fs, &map, 1, NULL);
    assert(rc == 0);

    // 3. 验证 map 状态 (通过宏读取 inode) 和 inode 状态
    assert(map.dirty == true);
    assert(mixfs_file_block_map_count(&map) == FIRST_FINODE_TABLE_SIZE + 1);
    assert(finode->inode_head.block_count == FIRST_FINODE_TABLE_SIZE + 1);
    assert(finode->next != NULL);
    assert(finode->next->mapping_table[0] > 0);

    mixfs_file_block_map_close(g_fs, &map);
    nvm_free(finode->next);
    nvm_free(finode);
    teardown();
    printf("通过\n");
}

void test_map_shrink_simple(void) {
    printf("正在运行测试: test_map_shrink_simple\n");
    setup();

    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    mixfs_file_block_map map;
    mixfs_file_block_map_open(g_fs, ino, &map);
    mixfs_file_block_map_grow(g_fs, &map, 5, NULL); // 初始有5个块

    assert(finode->inode_head.block_count == 5);
    uint32_t initial_free_blocks = g_fs->ssd_free_block_manager->ssd_free_block_num;

    // 收缩2个块
    int rc = mixfs_file_block_map_shrink(g_fs, &map, 2);
    assert(rc == 0);

    // 验证 map 状态 (通过宏读取 inode) 和 inode 状态
    assert(map.dirty == true);
    assert(mixfs_file_block_map_count(&map) == 3);
    assert(finode->inode_head.block_count == 3);
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == initial_free_blocks + 2);

    // 验证 bpos 是否被重置
    assert(map.bpos.bno == 0 && map.bpos.block == 0);

    mixfs_file_block_map_close(g_fs, &map);
    nvm_free(finode);
    teardown();
    printf("通过\n");
}

void test_map_shrink_across_inode_boundary(void) {
    printf("正在运行测试: test_map_shrink_across_inode_boundary\n");
    setup();
    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    mixfs_file_block_map map;
    mixfs_file_block_map_open(g_fs, ino, &map);
    mixfs_file_block_map_grow(g_fs, &map, FIRST_FINODE_TABLE_SIZE + 2, NULL);

    // 验证初始结构
    assert(finode->next != NULL);

    // 收缩3个块，使其不再需要扩展节点
    int rc = mixfs_file_block_map_shrink(g_fs, &map, 3); 
    assert(rc == 0);
    
    // 验证 map 状态 (通过宏读取 inode) 和 inode 状态
    assert(mixfs_file_block_map_count(&map) == FIRST_FINODE_TABLE_SIZE - 1);
    assert(finode->inode_head.block_count == FIRST_FINODE_TABLE_SIZE - 1);
    assert(finode->next == NULL); // 扩展节点必须被释放并移除

    mixfs_file_block_map_close(g_fs, &map);
    nvm_free(finode);
    teardown();
    printf("通过\n");
}


void test_map_free_all(void) {
    printf("正在运行测试: test_map_free_all\n");
    setup();

    mixfs_ino ino = create_test_inode();
    mixfs_finode_t* finode = MIXFS_GET_FINODE_PTR(ino);
    mixfs_file_block_map map;
    mixfs_file_block_map_open(g_fs, ino, &map);
    mixfs_file_block_map_grow(g_fs, &map, 10, NULL);

    uint32_t free_blocks_before_free = g_fs->ssd_free_block_manager->ssd_free_block_num;
    assert(free_blocks_before_free == 1000 - 10);

    int rc = mixfs_file_block_map_free_all(g_fs, &map);
    assert(rc == 0);

    // 验证 map 状态 (通过宏读取 inode) 和 inode 状态
    assert(mixfs_file_block_map_count(&map) == 0);
    assert(mixfs_file_block_map_size_offset(&map) == 0);
    assert(finode->inode_head.block_count == 0);
    assert(finode->inode_head.block_offset == 0);
    assert(map.dirty == true);

    // 验证资源管理器
    assert(g_fs->ssd_free_block_manager->ssd_free_block_num == 1000);

    mixfs_file_block_map_close(g_fs, &map);
    nvm_free(finode);
    teardown();
    printf("通过\n");
}


rtems_task Init(rtems_task_argument ignored) {
    printf("========= Starting file_block unit tests (new architecture) =========\n\n");
    
    test_map_open_and_close_new_arch();
    test_map_grow_simple();
    test_map_grow_across_inode_boundary();
    test_map_shrink_simple();
    test_map_shrink_across_inode_boundary();
    test_map_free_all();
    
    printf("\n========= All tests passed! =========\n");

   exit(0);
}