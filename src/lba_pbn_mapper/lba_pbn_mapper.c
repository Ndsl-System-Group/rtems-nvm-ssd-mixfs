#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "lba_pbn_mapper.h"
#include "mixfs/mixfs.h"
#include "ssd_accessor/ssd_accessor.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

#include <assert.h>

LbaPbnMap* InitLbaPbnMap(uint32_t total_lba_count) {
    LbaPbnMap* map = (LbaPbnMap*)malloc(sizeof(LbaPbnMap));
    if (!map) {
        return NULL;
    }

    map->table_size = total_lba_count;
    map->mapping_table = (LbaPbnMapEntry*)malloc(sizeof(LbaPbnMapEntry) * total_lba_count);
    if (!map->mapping_table) {
        free(map);
        return NULL;
    }
    
    // 初始化映射表，所有 PBN 设为0，表示无效/未映射
    memset(map->mapping_table, 0, sizeof(LbaPbnMapEntry) * total_lba_count);
    
    return map;
}

void DestroyLbaPbnMap(LbaPbnMap* map) {
    if (map) {
        free(map->mapping_table);
        free(map);
    }
}

int LbaPbnMap_Read(MixFsInfo* fs, uint32_t lba, void* buffer) {
    if (lba >= fs->lba_pbn_map->table_size) {
        return -EINVAL; // LBA 超出范围
    }

    // 1. 从映射表查找 LBA 对应的 PBN
    pbn_t pbn_to_read = fs->lba_pbn_map->mapping_table[lba].pbn;

    // 2. 如果 PBN 为0，表示该 LBA 从未被写入过，属于“空洞”
    if (pbn_to_read == 0) {
        // 对于读操作，返回全0的数据
        memset(buffer, 0, 4096); // TODO
        return 0;
    }

    // 3. 调用下层 SSD accessor 读取物理块
    int result = ReadSsd(fs->ssd_accessor, buffer, pbn_to_read);
    return (result >= 0) ? 0 : result; // 如果返回非负数(成功)，则转换为0
}

int LbaPbnMap_Write(MixFsInfo* fs, uint32_t lba, const void* buffer) {
    if (lba >= fs->lba_pbn_map->table_size) {
        return -EINVAL; // LBA 超出范围
    }

    // --- 写时追加核心逻辑 ---

    // 1. 获取该 LBA 当前映射的旧 PBN
    pbn_t old_pbn = fs->lba_pbn_map->mapping_table[lba].pbn;

    // 2. 从空闲块管理器申请一个新的物理块
    int new_pbn_int = AllocSsdBlock(fs->ssd_free_block_manager, 1);
    if (new_pbn_int < 0) {
        printf("LbaPbnMap_Write: 无法分配新的物理块\n");
        return -ENOSPC; // No space left on device
    }
    pbn_t new_pbn = (pbn_t)new_pbn_int;

    // 3. 将数据写入到这个新的物理块中
    if (WriteSsd(fs->ssd_accessor, (void*)buffer, new_pbn) < 0) {
        printf("LbaPbnMap_Write: 写入新的物理块 %u 失败\n", new_pbn);
        // 写失败，必须将刚刚申请的块还回去，防止块泄漏
        FreeSsdBlock(fs->ssd_free_block_manager, new_pbn, 1);
        return -EIO;
    }

    // 4. 更新 LBA-PBN 映射表，将 LBA 指向新的 PBN
    fs->lba_pbn_map->mapping_table[lba].pbn = new_pbn;
    
    //TODO
    // 5. 如果存在一个旧的 PBN，将其释放回空闲块管理器
    //    这标志着旧数据块已失效，可以被回收。
    if (old_pbn > 0) {
        FreeSsdBlock(fs->ssd_free_block_manager, old_pbn, 1);
    }
    
    return 0;
}