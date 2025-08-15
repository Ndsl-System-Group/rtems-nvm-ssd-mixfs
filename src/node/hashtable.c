#include <errno.h>
#include <stdlib.h>
#include <rtems.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>

#include "hashtable.h"

static uint32_t hash_string(const char *str) {
  uint32_t hash = 5381;
  int c;
  for (int i = 0; i < MIXFS_FILENAME_MAX && (c = str[i]) != '\0'; ++i) {
    hash = ((hash << 5) + hash) + c; // hash * 33 + c
  }
   return hash % MAX_HASH_TABLE_SIZE; 
}


mixfs_ino find(HashTable_t *table, const char *name, uint32_t* entry_off) {
  uint32_t index = hash_string(name);
  uint32_t start_index = index;

  while (true) {
    HashNode_t *entry = &table->entries[index];

    // 如果槽位为空，说明文件名不存在
    if (entry->ino == EMPTY_INO) {
      return EMPTY_INO; 
    }

    // 如果槽位不是已删除状态，并且文件名匹配
    if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
      if(entry_off)
         *entry_off = index;
      return entry->ino; // Found!
    }

    // 线性探测：移动到下一个槽位，并处理环绕
    index = (index + 1)  % MAX_HASH_TABLE_SIZE;

    // 如果我们已经绕了一圈回到了起点，说明不存在
    if (index == start_index) {
      return EMPTY_INO; 
    }
  }
}

int insert(HashTable_t *table, const char *name, size_t namelen, mixfs_ino ino, uint16_t file_type) {
  if (table->count >= MAX_HASH_TABLE_SIZE) {
    return ENOSPC; // No space left in directory
  }

  if (ino == EMPTY_INO || ino == DELETED_INO) {
      return EINVAL; // Invalid inode number to insert
  }

  uint32_t index = hash_string(name);
  uint32_t start_index = index;

  while (true) {
    HashNode_t *entry = &table->entries[index];

    //已经存在
    if(entry->ino != DELETED_INO && strcmp(entry->name, name)==0){
      return EEXIST;
    }

    // 找到了一个空槽或已删除的槽，可以插入
    if (entry->ino == EMPTY_INO || entry->ino == DELETED_INO) {
      int cpy_len = namelen > MIXFS_FILENAME_MAX ? MIXFS_FILENAME_MAX : namelen;
      memcpy(entry->name, name, cpy_len);
      entry->name[cpy_len] = '\0'; // 确保 null 结尾
      entry->file_type = file_type;
      //TODO:写回nvm
      entry->ino = ino;
      //TODO:写回nvm
      table->count++;
      return 0; // Success
    }

    // 线性探测
    index = (index + 1)  % MAX_HASH_TABLE_SIZE;

    if (index == start_index) {
      // 理论上不应该到这里，因为前面有 count 检查
      return ENOSPC; 
    }
  }
}

void create_hashtable(HashTable_t *table)
{
  memset(table,0,sizeof(HashTable_t));
}


int delete_key(HashTable_t *table, const char *name)
{
    uint32_t index = hash_string(name);
    uint32_t start_index = index;

    while (true) {
        HashNode_t *entry = &table->entries[index];

        // If we hit an empty slot, the key doesn't exist.
        if (entry->ino == EMPTY_INO) {
            return ENOENT; // Not found
        }

        // Found a matching entry that is not already deleted.
        if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
            entry->ino = DELETED_INO; // Mark as deleted (tombstone)
            table->count--;
            return 0; // Success
        }

        // Linear probing
        index = (index + 1)  % MAX_HASH_TABLE_SIZE;

        // If we've looped back to the start
        if (index == start_index) {
            return ENOENT; // Not found
        }
    }
}


int delete_by_off(HashTable_t *table, uint32_t entry_off){
  if(entry_off >= MAX_HASH_TABLE_SIZE){
    return EINVAL;
  }

  HashNode_t *entry = &table->entries[entry_off];
  if(entry->ino == DELETED_INO || entry->ino == EMPTY_INO){
    return ENOENT;
  }

  entry->ino = DELETED_INO; // Mark as deleted (tombstone)
  table->count--;
  return 0;
}


int update(HashTable_t *table, const char *name, mixfs_ino new_ino, uint16_t file_type)
{
    uint32_t index = hash_string(name);
    uint32_t start_index = index;
    
    // It's illegal to update to an empty or deleted marker.
    if (new_ino == EMPTY_INO || new_ino == DELETED_INO) {
        return EINVAL;
    }

    while (true) {
        HashNode_t *entry = &table->entries[index];

        // If we hit an empty slot, the key doesn't exist.
        if (entry->ino == EMPTY_INO) {
            return ENOENT; // Not found
        }

        // Found a matching entry that is not deleted.
        if (entry->ino != DELETED_INO && strcmp(entry->name, name) == 0) {
          entry->file_type = file_type;
          //TODO:写回nvm
          entry->ino = new_ino; // Perform the update
          //TODO:写回nvm
          return 0; // Success
        }

        // Linear probing
        index = (index + 1)  % MAX_HASH_TABLE_SIZE;

        // If we've looped back to the start
        if (index == start_index) {
            return ENOENT; // Not found
        }
    }
}

uint16_t hashtable_get_entry_count(HashTable_t *table){
  return table->count;
}