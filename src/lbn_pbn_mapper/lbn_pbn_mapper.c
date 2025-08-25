#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "lbn_pbn_mapper.h"
#include "mixfs/mixfs.h"
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

#include <assert.h>

LbnPbnMap* InitLbnPbnMap(uint32_t total_lbn_count) {
    LbnPbnMap* map = (LbnPbnMap*)malloc(sizeof(LbnPbnMap));
    if (!map) {
        return NULL;
    }

    map->table_size = total_lbn_count;
    map->mapping_table = (LbnPbnMapEntry*)malloc(sizeof(LbnPbnMapEntry) * total_lbn_count);
    if (!map->mapping_table) {
        free(map);
        return NULL;
    }
    
    // 初始化映射表，所有 PBN 设为0，表示无效/未映射
    memset(map->mapping_table, 0, sizeof(LbnPbnMapEntry) * total_lbn_count);
    
    return map;
}

void DestroyLbnPbnMap(LbnPbnMap* map) {
    if (map) {
        free(map->mapping_table);
        free(map);
    }
}

int lbnPbnMap_Read(MixFsInfo* fs, uint32_t lbn, void* buffer) {
    if (lbn >= fs->lbn_pbn_map->table_size) {
        return -EINVAL; // lbn 超出范围
    }

    // 1. 从映射表查找 lbn 对应的 PBN
    pbn_t pbn_to_read = fs->lbn_pbn_map->mapping_table[lbn].pbn;

    // 2. 如果 PBN 为0，表示该 lbn 从未被写入过，属于“空洞”
    if (pbn_to_read == 0) {
        // 对于读操作，返回全0的数据
        memset(buffer, 0, 4096); // TODO
        return 0;
    }

    // 3. 调用下层 SSD accessor 读取物理块
    int result = ReadSsd(fs->ssd_accessor, buffer, pbn_to_read);
    return (result >= 0) ? 0 : result; // 如果返回非负数(成功)，则转换为0
}

int lbnPbnMap_Write(MixFsInfo* fs, uint32_t lbn, const void* buffer) {
    if (lbn >= fs->lbn_pbn_map->table_size) {
        return -EINVAL; // lbn 超出范围
    }

    // --- 写时追加核心逻辑 ---

    // 1. 获取该 lbn 当前映射的旧 PBN
    pbn_t old_pbn = fs->lbn_pbn_map->mapping_table[lbn].pbn;

    // 2. 从空闲块管理器申请一个新的物理块
    int new_pbn_int = AllocSsdBlock(fs->ssd_free_block_manager, 1);
    if (new_pbn_int < 0) {
        printf("lbnPbnMap_Write: 无法分配新的物理块\n");
        return -ENOSPC; // No space left on device
    }
    pbn_t new_pbn = (pbn_t)new_pbn_int;

    // 3. 将数据写入到这个新的物理块中
    if (WriteSsd(fs->ssd_accessor, (void*)buffer, new_pbn) < 0) {
        printf("lbnPbnMap_Write: 写入新的物理块 %u 失败\n", new_pbn);
        // 写失败，必须将刚刚申请的块还回去，防止块泄漏
        FreeSsdBlock(fs->ssd_free_block_manager, new_pbn, 1);
        return -EIO;
    }

    // 4. 更新 lbn-PBN 映射表，将 lbn 指向新的 PBN
    fs->lbn_pbn_map->mapping_table[lbn].pbn = new_pbn;
    
    //TODO
    // 5. 如果存在一个旧的 PBN，将其释放回空闲块管理器
    //    这标志着旧数据块已失效，可以被回收。
    if (old_pbn > 0) {
        FreeSsdBlock(fs->ssd_free_block_manager, old_pbn, 1);
    }
    
    return 0;
}

int LbnPbnMap_AllocateNewlbn(MixFsInfo* fs, uint32_t* new_lbn_out) {
    // 1. 分配一个物理块作为这个 lbn 的第一个 home
    int pbn_int = AllocSsdBlock(fs->ssd_free_block_manager, 1);
    if (pbn_int < 0) {
        return -ENOSPC;
    }
    pbn_t new_pbn = (pbn_t)pbn_int;

    // 2. 简化策略：我们使用 PBN 本身作为 lbn。
    //    这意味着每个 lbn 在创建时都与一个物理块绑定。
    //    在更复杂的系统中，lbn 可以独立于 PBN 分配。
    uint32_t new_lbn = (uint32_t)new_pbn;
    
    // 3. 检查 lbn 是否冲突 (理论上不应该，因为 PBN 是唯一的)
    if (new_lbn >= fs->lbn_pbn_map->table_size || fs->lbn_pbn_map->mapping_table[new_lbn].pbn != 0) {
        // 发生了严重错误，分配的 PBN 对应的 lbn 竟然已被使用
        // 释放块并返回错误
        FreeSsdBlock(fs->ssd_free_block_manager, new_pbn, 1);
        return -EIO;
    }

    // 4. 创建映射
    fs->lbn_pbn_map->mapping_table[new_lbn].pbn = new_pbn;

    *new_lbn_out = new_lbn;
    return 0;
}

int LbnPbnMap_Deallocatelbn(MixFsInfo* fs, uint32_t lbn) {
    if (lbn == 0 || lbn >= fs->lbn_pbn_map->table_size) {
        return -EINVAL; // lbn 0 或越界 lbn 不应被释放
    }

    // 1. 查找 lbn 当前映射的 PBN
    pbn_t pbn_to_free = fs->lbn_pbn_map->mapping_table[lbn].pbn;

    // 2. 如果 PBN 有效，则释放物理块
    if (pbn_to_free > 0) {
        FreeSsdBlock(fs->ssd_free_block_manager, pbn_to_free, 1);
    }

    // 3. 清除映射表中的条目
    fs->lbn_pbn_map->mapping_table[lbn].pbn = 0;

    return 0;
}