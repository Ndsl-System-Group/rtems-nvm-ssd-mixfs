#ifndef lbn_PBN_MAPPER_H
#define lbn_PBN_MAPPER_H

#include <stdint.h>
#include <stdbool.h>

struct MixFsInfo;
typedef struct MixFsInfo MixFsInfo;

typedef uint32_t pbn_t;

// LBN 到 PBN 的映射表项
typedef struct {
    pbn_t pbn;
    // bool is_valid; // 有效位,用于垃圾回收
} LbnPbnMapEntry;

// 映射管理器结构体
typedef struct {
    LbnPbnMapEntry* mapping_table;
    uint32_t table_size; // 映射表的大小，应等于SSD的总逻辑块数！
} LbnPbnMap;


/**
 * @brief 初始化 LBN-PBN 映射管理器
 * @param total_lbn_count SSD支持的总逻辑块数量
 * @return 成功则返回 lbnPbnMap 指针，失败返回 NULL
 */
LbnPbnMap* InitLbnPbnMap(uint32_t total_lbn_count);

/**
 * @brief 销毁 lbn-PBN 映射管理器
 * @param map 指向 lbnPbnMap 实例的指针
 */
void DestroyLbnPbnMap(LbnPbnMap* map);

/**
 * @brief 读取一个逻辑块
 * @param fs MixFsInfo 实例，用于访问底层模块
 * @param lbn 要读取的逻辑块地址
 * @param buffer 用于存放读取数据的缓冲区
 * @return 成功返回 0，失败返回负数错误码
 */
int LbnPbnMap_Read(MixFsInfo* fs, uint32_t lbn, void* buffer);

/**
 * @brief 写入一个逻辑块 (采用写时追加/复制策略)
 * @param fs MixFsInfo 实例，用于访问底层模块
 * @param lbn 要写入的逻辑块地址
 * @param buffer 包含要写入数据的缓冲区
 * @return 成功返回 0，失败返回负数错误码
 */
int LbnPbnMap_Write(MixFsInfo* fs, uint32_t lbn, const void* buffer);

/**
 * @brief 分配一个新的 lbn-PBN 对，用于文件增长
 * @param fs MixFsInfo 实例
 * @param new_lbn_out [输出] 分配到的新 lbn
 * @return 成功返回 0，失败返回负数错误码
 */
int LbnPbnMap_AllocateNewlbn(MixFsInfo* fs, uint32_t* new_lbn_out);

/**
 * @brief 释放一个 lbn 及其关联的 PBN，用于文件收缩
 * @param fs MixFsInfo 实例
 * @param lbn 要释放的 lbn
 * @return 成功返回 0，失败返回负数错误码
 */
int LbnPbnMap_Deallocatelbn(MixFsInfo* fs, uint32_t lbn);

#endif