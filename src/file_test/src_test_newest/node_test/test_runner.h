// START OF FILE: test_runner.h

#ifndef TEST_RUNNER_H
#define TEST_RUNNER_H

#include <stdio.h>

// 全局变量，用于统计测试结果
static int tests_run = 0;
static int tests_failed = 0;

// 打印测试套件的开始信息
#define TEST_SUITE_START(name) \
    printf("\n--- Test Suite: %s ---\n", name)

// 打印测试套件的总结信息
#define TEST_SUITE_END() \
    do { \
        printf("\n--- Test Summary ---\n"); \
        printf("Total tests: %d\n", tests_run); \
        printf("Tests passed: %d\n", tests_run - tests_failed); \
        printf("Tests failed: %d\n", tests_failed); \
        printf("--------------------\n"); \
    } while (0)

// 定义一个测试用例
// ##__VA_ARGS__ 是一个 GCC 扩展，用于处理可变参数为空的情况
#define TEST_CASE(name, ...) \
    do { \
        printf("  [TEST] %s ... \n", name); \
        fflush(stdout); \
        if (test_case_##__VA_ARGS__()) { \
            printf("\033[32mPASSED\033[0m\n"); \
        } else { \
            printf("\033[31mFAILED\033[0m\n"); \
            tests_failed++; \
        } \
        tests_run++; \
    } while (0)

// 断言宏：检查条件是否为真
#define ASSERT_TRUE(condition) \
    do { \
        if (!(condition)) { \
            printf("\n    ASSERT FAILED at %s:%d: Condition '%s' is not true.", __FILE__, __LINE__, #condition); \
            return false; \
        } \
    } while (0)

#define ASSERT_FALSE(condition) \
    do { \
        if (condition) { \
            printf("\n    ASSERT FAILED at %s:%d: Condition '%s' is not false.", __FILE__, __LINE__, #condition); \
            return false; \
        } \
    } while (0)
    

#define ASSERT_NOT_NULL(ptr) \
    do { \
        if ((ptr) == NULL) { \
            printf("\n    ASSERT FAILED at %s:%d: Pointer '%s' is NULL.", __FILE__, __LINE__, #ptr); \
            return false; \
        } \
    } while (0)

#define ASSERT_NULL(ptr) \
    do { \
        if ((ptr) != NULL) { \
            printf("\n    ASSERT FAILED at %s:%d: Pointer '%s' is not NULL.", __FILE__, __LINE__, #ptr); \
            return false; \
        } \
    } while (0)
    
#define ASSERT_EQUAL(a, b) \
    do { \
        if ((a) != (b)) { \
            /* Note: This requires a format specifier, works for integer types */ \
            printf("\n    ASSERT FAILED at %s:%d: '%s' (0x%lx) != '%s' (0x%lx).", __FILE__, __LINE__, #a, (unsigned long)(a), #b, (unsigned long)(b)); \
            return false; \
        } \
    } while (0)

#endif // TEST_RUNNER_H