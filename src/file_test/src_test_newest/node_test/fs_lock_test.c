
#include <rtems.h>
#include <rtems/thread.h> 
#include <stdio.h>
#include <stdbool.h> 

#include "mixfs_file_systerm.h"  
#include "test_runner.h" 

// --- 全局变量和前向声明 ---
static mixfs_file_system_t g_mixfs; // 用于测试的文件系统实例

// 用于多线程测试的共享资源
static volatile int g_shared_counter = 0;
static volatile int g_tasks_completed = 0;
#define NUM_TEST_TASKS 3
#define INCREMENTS_PER_TASK 1000

// 任务ID数组
static rtems_id task_ids[NUM_TEST_TASKS];

// 测试任务入口函数
rtems_task test_task_entry(rtems_task_argument arg);

// --- 测试用例函数 ---

/**
 * @brief 测试基本的文件系统锁初始化、加锁和解锁功能。
 */
static bool test_case_basic_lock_unlock(void) {
    // 1. 初始化文件系统锁
    mxifs_init_fs_lock(&g_mixfs);
    printf("    Lock initialized.\n");

    // 2. 尝试加锁
    mixfs_lock(&g_mixfs);
    printf("    Lock acquired successfully.\n");

    // 3. 尝试解锁
    mixfs_unlock(&g_mixfs);
    printf("    Lock released successfully.\n");

    // 如果没有崩溃或死锁，则认为通过。对于这种简单的API，很难用ASSERT_TRUE直接验证锁的状态。
    // 更高级的测试可能需要内部调试钩子来验证互斥体的计数或所有权。
    // 这里我们假设如果加锁和解锁操作没有导致错误，并且后续测试能够运行，那么基本功能是正常的。
    return true;
}

/**
 * @brief 测试递归锁的功能。
 */
static bool test_case_recursive_lock(void) {
    // 重新初始化锁，确保测试独立性
    mxifs_init_fs_lock(&g_mixfs);
    printf("    Lock re-initialized for recursive test.\n");

    // 第一次加锁
    mixfs_lock(&g_mixfs);
    printf("    First lock acquired.\n");

    // 第二次加锁（应成功，因为是递归锁）
    mixfs_lock(&g_mixfs);
    printf("    Second lock acquired (recursive).\n");

    // 第一次解锁
    mixfs_unlock(&g_mixfs);
    printf("    First lock released.\n");

    // 尝试在锁仍被持有的情况下再次加锁（应成功，因为递归锁需要匹配的解锁次数）
    mixfs_lock(&g_mixfs);
    printf("    Third lock acquired (after one unlock, still held).\n");

    // 第二次解锁
    mixfs_unlock(&g_mixfs);
    printf("    Second lock released.\n");

    // 第三次解锁
    mixfs_unlock(&g_mixfs);
    printf("    Third lock released (final unlock).\n");

    // 如果执行到这里没有死锁或错误，则认为递归锁功能正常
    return true;
}

/**
 * @brief 测试多个任务对共享资源的并发访问，验证锁的互斥性。
 */
static bool test_case_multithreaded_lock(void) {
    printf("    Starting multithreaded lock test with %d tasks, each incrementing %d times.\n",
           NUM_TEST_TASKS, INCREMENTS_PER_TASK);

    // 重新初始化锁和共享计数器
    mxifs_init_fs_lock(&g_mixfs);
    g_shared_counter = 0;
    g_tasks_completed = 0;

    // 创建并启动多个任务
    for (int i = 0; i < NUM_TEST_TASKS; ++i) {
        rtems_status_code sc = rtems_task_create(
            rtems_build_name('T', 'S', 'K', '0' + i), // Task name
            RTEMS_MINIMUM_PRIORITY + 1,              // Priority
            RTEMS_MINIMUM_STACK_SIZE * 2,            // Stack size
            RTEMS_DEFAULT_MODES,                     // Modes
            RTEMS_DEFAULT_ATTRIBUTES,                // Attributes
            &task_ids[i]                             // Task ID output
        );
        ASSERT_EQUAL(sc, RTEMS_SUCCESSFUL);

        sc = rtems_task_start(task_ids[i], test_task_entry, (rtems_task_argument)i);
        ASSERT_EQUAL(sc, RTEMS_SUCCESSFUL);
    }
    printf("    All test tasks created and started.\n");

    // 等待所有任务完成
    // 在实时系统中，避免忙等待。这里使用 rtems_task_wake_after 模拟等待，
    // 在生产代码中应使用事件、信号量或消息队列来更精确地同步。
    int wait_attempts = 0;
    while (g_tasks_completed < NUM_TEST_TASKS && wait_attempts < 1000) {
        rtems_task_wake_after(rtems_clock_get_ticks_per_second() / 100); // 等待10毫秒
        wait_attempts++;
    }
    printf("    All test tasks completed or wait timed out.\n");

    // 验证最终的共享计数器值
    // 如果锁工作正常，那么每个任务的每次增量都应该被正确处理。
    // 最终计数器值 = 任务数 * 每个任务的增量数
    int expected_counter_value = NUM_TEST_TASKS * INCREMENTS_PER_TASK;
    printf("    Final shared counter: %d, Expected: %d\n", g_shared_counter, expected_counter_value);
    ASSERT_EQUAL(g_shared_counter, expected_counter_value);

    // 销毁任务（如果它们没有自删除的话）
    // 在 test_task_entry 中使用了 rtems_task_delete(RTEMS_SELF); 所以这里不需要额外删除。

    return true;
}

/**
 * @brief 测试任务的入口函数，用于多线程并发访问。
 * @param arg 任务参数（这里是任务索引）
 */
rtems_task test_task_entry(rtems_task_argument arg) {
    int task_idx = (int)arg;
    // printf("    Task %d started.\n", task_idx);

    for (int i = 0; i < INCREMENTS_PER_TASK; ++i) {
        // 加锁保护共享资源
        mixfs_lock(&g_mixfs);

        // 访问共享资源（临界区）
        g_shared_counter++;

        // 解锁
        mixfs_unlock(&g_mixfs);

        // 引入少量延迟，增加任务切换和竞态条件的可能性
        // rtems_task_wake_after(1); // 让出CPU，但可能导致测试时间过长
    }

    // 标记任务完成
    g_tasks_completed++;
    // printf("    Task %d completed. g_tasks_completed: %d\n", task_idx, g_tasks_completed);

    rtems_task_delete(RTEMS_SELF); // 任务自删除
}


// --- 测试运行器 ---
void run_fs_lock_tests(void) {

    TEST_SUITE_START("Hash Table Tests");

    // Run each test case
    TEST_CASE("test case basic lock unlock",basic_lock_unlock);
    TEST_CASE("test case recursive lock",recursive_lock);
    TEST_CASE("test case multithreaded lock",multithreaded_lock);

    TEST_SUITE_END();
}