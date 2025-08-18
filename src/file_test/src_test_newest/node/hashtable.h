#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include <rtems.h>


// The inode number or ino.
typedef uint64_t mixfs_ino;

#define MIXFS_FILENAME_MAX 63  // 定义一个合理的最大文件名长度
#define MAX_HASH_TABLE_SIZE 50 // 一个目录 inode 内最多存 13 个文件
#define EMPTY_INO   0 // 一个特殊的 inode 值表示空槽
#define DELETED_INO 0xFFFFFFFF // 被删除的inode


typedef struct {
  mixfs_ino ino;
  uint16_t file_type;
  char name[MIXFS_FILENAME_MAX + 1];
} HashNode_t;


typedef struct {
  HashNode_t entries[MAX_HASH_TABLE_SIZE];    //Array of hash table entries (the buckets).
  uint16_t count;   //The number of valid items
} HashTable_t;

void create_hashtable(HashTable_t *table);
mixfs_ino find(HashTable_t *table, const char *name, uint32_t* entry_off);
int insert(HashTable_t *table, const char *name, size_t namelen, mixfs_ino ino, uint16_t file_type);
int delete_key(HashTable_t *table, const char *name);
int delete_by_off(HashTable_t *table, uint32_t entry_off);
int update(HashTable_t *table, const char *name, mixfs_ino new_ino, uint16_t file_type);
uint16_t hashtable_get_entry_count(HashTable_t *table);


#endif // FS_HASH_TABLE_H // Renamed header guard