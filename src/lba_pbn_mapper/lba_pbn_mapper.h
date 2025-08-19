#ifndef LBA_PBN_MAPPER_H
#define LBA_PBN_MAPPER_H

#include <stdint.h>
#include <stdbool.h>

struct MixFsInfo;
typedef struct MixFsInfo MixFsInfo;

// 定义 PBN 类型，与 LBA (buffer_block_no) 区分
typedef uint32_t pbn_t;

// LBA 到 PBN 的映射表项
typedef struct {
    pbn_t pbn;
    // bool is_valid; // 有效位,用于垃圾回收
} LbaPbnMapEntry;

// 映射管理器结构体
typedef struct {
    LbaPbnMapEntry* mapping_table;
    uint32_t table_size; // 映射表的大小，应等于SSD的总逻辑块数！
} LbaPbnMap;


/**
 * @brief 初始化 LBA-PBN 映射管理器
 * @param total_lba_count SSD支持的总逻辑块数量
 * @return 成功则返回 LbaPbnMap 指针，失败返回 NULL
 */
LbaPbnMap* InitLbaPbnMap(uint32_t total_lba_count);

/**
 * @brief 销毁 LBA-PBN 映射管理器
 * @param map 指向 LbaPbnMap 实例的指针
 */
void DestroyLbaPbnMap(LbaPbnMap* map);

/**
 * @brief 读取一个逻辑块
 * @param fs MixFsInfo 实例，用于访问底层模块
 * @param lba 要读取的逻辑块地址
 * @param buffer 用于存放读取数据的缓冲区
 * @return 成功返回 0，失败返回负数错误码
 */
int LbaPbnMap_Read(MixFsInfo* fs, uint32_t lba, void* buffer);

/**
 * @brief 写入一个逻辑块 (采用写时追加/复制策略)
 * @param fs MixFsInfo 实例，用于访问底层模块
 * @param lba 要写入的逻辑块地址
 * @param buffer 包含要写入数据的缓冲区
 * @return 成功返回 0，失败返回负数错误码
 */
int LbaPbnMap_Write(MixFsInfo* fs, uint32_t lba, const void* buffer);

#endif