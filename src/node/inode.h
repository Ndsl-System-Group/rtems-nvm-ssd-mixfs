#ifndef MIXFS_INODE_H
#define MIXFS_INODE_H

#include <fcntl.h>
#include <rtems.h>
#include <rtems/bdbuf.h>
#include <rtems/fs.h>
#include <rtems/thread.h>
#include <sys/stat.h>
#include <time.h>

#include "hashtable.h"
// #include "mixfs/mixfs_info" // 8.26 联调注释
#include "file_block/file_block_pos.h"

#define MAX_MAPPING_TABLE_SIZE 50

#define F_INODE_SIZE 1024
#define D_INODE_SIZE 4096

/**
 * The time in the file system.
 */
typedef uint64_t mixfs_time;

typedef struct mixfs_inode_head_t {
  uint16_t links;  // 硬链接计数
  uint16_t mode;   // 文件模式：包含文件类型（如普通文件、目录）和访问权限。
  uint16_t reference_count;  // 内存引用计数

  uint16_t block_offset;  // 块内偏移量：最后一个数据块中有效数据的字节数。
  uint32_t block_count;   // 文件数据占用的逻辑块总数。

  uint32_t std_uid;  // 文件所有者的用户标识符
  uint32_t std_gid;  // 文件所有者的组标识符。

  off_t size;  // 文件大小（字节）

  mixfs_time atime;  // 最后一次访问文件的时间
  mixfs_time mtime;  // 最后一次修改文件的时间
  mixfs_time ctime;  // 最后一次修改 inode 的时间

} mixfs_inode_head_t;

// 数据inode里面的映射表项
// typedef struct map_entry_t{
//     uint32_t off;
//     uint32_t lba;
// } map_entry_t;

// // 数据inode里面的映射表
// typedef struct file_mapping_table_t{
//     map_entry_t entries[MAX_MAPPING_TABLE_SIZE];
//     uint32_t entry_count;
// } file_mapping_table_t;

typedef struct mixfs_finode_t mixfs_finode_t;
typedef struct mixfs_finode_b mixfs_finode_b;

#define FIRST_FINODE_BUFFER_SIZE \
  (F_INODE_SIZE - sizeof(mixfs_inode_head_t) - sizeof(mixfs_finode_t*))
#define FINODE_BUFFER_SIZE (F_INODE_SIZE - sizeof(mixfs_finode_t*))
#define FIRST_FINODE_TABLE_SIZE (FIRST_FINODE_BUFFER_SIZE / sizeof(uint32_t))
#define FINODE_TABLE_SIZE (FINODE_BUFFER_SIZE / sizeof(uint32_t))

/**
 * The file inode.
 */
struct mixfs_finode_b {
  mixfs_finode_b* next;

  mixfs_file_block_no mapping_table[FINODE_TABLE_SIZE];
};

struct mixfs_finode_t {
  mixfs_inode_head_t inode_head;
  mixfs_finode_b* next;
  union {
    mixfs_file_block_no mapping_table[FIRST_FINODE_TABLE_SIZE];
    // // 小文件直接存放数据
    // char data_buffer[FIRST_FINODE_BUFFER_SIZE]; //
    // 数据缓冲区，用于存储小文件的数据
  } data;
};

/**
 * The dir inode.
 */
typedef struct mixfs_dir_inode_t {
  mixfs_inode_head_t inode_head;
  void* ht_chain;  // 当dinode的目录项不够存的时候。用于存放新分配的hash表
  HashTable_t hash_table;  // 哈希表结构体

} mixfs_dinode_t;

extern const rtems_filesystem_file_handlers_r mixfs_dir_handlers;
extern const rtems_filesystem_file_handlers_r mixfs_file_handlers;

#define MIXFS_GET_DINODE_PTR(_dino) ((mixfs_dinode_t*)_dino)
#define MIXFS_GET_FINODE_PTR(_fino) ((mixfs_finode_t*)_fino)
#define MIXFS_GET_INODE_HEAD_PTR(_ino_val) ((mixfs_inode_head_t*)_ino_val)

#define MIXFS_GET_DINO_FROM_PTR(_dinode_ptr) \
  ((mixfs_ino)(uintptr_t)(_dinode_ptr))
#define MIXFS_GET_FINO_FROM_PTR(_finode_ptr) \
  ((mixfs_ino)(uintptr_t)(_finode_ptr))
#define MIXFS_GET_INO_FROM_HEAD_PTR(_inode_head_ptr) \
  ((mixfs_ino)(uintptr_t)(_inode_head_ptr))

/* Return the file system structure given a path location.
 *
 * @param[in] _loc is a pointer to the path location.
 * @return MixFsInfo*
 */
#define MIXFS_GET_FSINFO_STRUCTURE(_loc) \
  ((MixFsInfo*)((_loc)->mt_entry->fs_info))

/**
 * Get the ino from the I/O pointer.
 *
 * @param[in] _iop is the I/O pointer.
 * @return ino
 */
#define MIXFS_GET_IOP_INO(_iop) ((intptr_t)(_iop)->pathinfo.node_access)

/**
 * Get the inode number (ino) given a path location.
 *
 * @param[in] _loc is a pointer to the path location.
 * @return MIXFS_ino The inode number in the path location.
 */
#define MIXFS_GET_PATHLOC_INO(_loc) ((mixfs_ino)(intptr_t)((_loc)->node_access))

static inline mode_t mixfs_to_posix_mode(uint16_t mixfs_mode) {
  mode_t posix_mode = 0;

  // Convert file type (S_IFMT)
  if (mixfs_mode & S_IFDIR) {
    posix_mode |= S_IFDIR;
  } else if (mixfs_mode & S_IFREG) {
    posix_mode |= S_IFREG;
  }
  // Add other types if your system supports them (S_IFBLK, S_IFCHR, S_IFLNK,
  // etc.) else if (mixfs_mode & S_IFBLK) { posix_mode |= S_IFBLK; } else if
  // (mixfs_mode & S_IFCHR) { posix_mode |= S_IFCHR; } else if (mixfs_mode &
  // S_IFLNK) { posix_mode |= S_IFLNK; } else { posix_mode |= S_IFREG; } //
  // Default to regular file if type not explicitly set

  // Convert permission bits (S_IRWXU, S_IRWXG, S_IRWXO)
  posix_mode |=
      (mixfs_mode &
       0x1FF);  // Assuming standard permission bits are directly mapped

  return posix_mode;
}

static inline uint16_t mixfs_get_dinode_mode(mixfs_dinode_t* dinode_ptr) {
  if (dinode_ptr == NULL) {
    errno = EINVAL;
    return 0;
  }
  return dinode_ptr->inode_head.mode;
}

static inline uint16_t mixfs_get_fnode_mode(mixfs_finode_t* fnode_ptr) {
  if (fnode_ptr == NULL) {
    errno = EINVAL;
    return 0;
  }
  return fnode_ptr->inode_head.mode;
}

// 通用的获取模式的函数
static inline uint16_t mixfs_get_node_mode(mixfs_inode_head_t* node_head) {
  if (node_head == NULL) {
    errno = EINVAL;
    return 0;
  }
  return node_head->mode;
}

static inline uint16_t mixfs_get_links(mixfs_inode_head_t* node_head) {
  if (node_head == NULL) {
    errno = EINVAL;
    return 0;
  }
  return node_head->links;
}

static inline void mixfs_set_links(mixfs_inode_head_t* node_head,
                                   uint16_t links_count) {
  node_head->links = links_count;
}

// 设置inode 访问，修改，状态更新 时间的函数（秒级）
static inline void mixfs_node_set_atime(mixfs_inode_head_t* node_head) {
  struct timespec ts;
  rtems_clock_get_realtime(&ts);
  node_head->atime = (mixfs_time)ts.tv_sec;
}

static inline void mixfs_node_set_ctime(mixfs_inode_head_t* node_head) {
  struct timespec ts;
  rtems_clock_get_realtime(&ts);
  node_head->ctime = (mixfs_time)ts.tv_sec;
}

static inline void mixfs_node_set_mtime(mixfs_inode_head_t* node_head) {
  struct timespec ts;
  rtems_clock_get_realtime(&ts);
  node_head->mtime = (mixfs_time)ts.tv_sec;
}

static inline void mixfs_node_set_atime_mtime(mixfs_inode_head_t* node_head) {
  struct timespec ts;
  rtems_clock_get_realtime(&ts);
  node_head->atime = (mixfs_time)ts.tv_sec;
  node_head->mtime = (mixfs_time)ts.tv_sec;
}

static inline void mixfs_node_set_atime_ctime_mtime(
    mixfs_inode_head_t* node_head) {
  struct timespec now;
  rtems_clock_get_realtime(&now);
  node_head->ctime = now.tv_sec;
  node_head->mtime = now.tv_sec;
  node_head->atime = now.tv_sec;
}

// 函数声明
ssize_t mixfs_dir_read(mixfs_dinode_t* dinode, rtems_libio_t* iop, void* buffer,
                       size_t count);
void mixfs_dir_fstat(dev_t dev, mixfs_dinode_t* dinode, struct stat* buf,
                     mixfs_ino ino);
int dinode_get_dirent_count(mixfs_dinode_t* dinode);
int dinode_get_sum_entries(mixfs_dinode_t* dinode);

bool is_dir(void* node);
bool FindEntryInDirNode(mixfs_dinode_t* dir_node, void** entry_node,
                        const char* token, size_t tokenlen);
bool check_flag(void* node, uint16_t flags);
int del_entry(mixfs_dinode_t* dir_node, uint32_t entry_off);
int add_entry(mixfs_dinode_t* dir_node, mixfs_ino entry_ino, const char* name,
              size_t namelen, uint16_t mode);
mixfs_ino find_entry(mixfs_dinode_t* dir_node, const char* name,
                     uint32_t* entry_off);
int mixfs_fchomd(void* node, uint16_t mode);
int mixfs_chown(void* node, uint32_t owner, uint32_t group);
// int release_reference(void* node);
// int increase_reference(void* node);

// **原则**: 头文件只做声明，不做定义。
// 我们只声明底层函数的原型，让链接器知道它们的存在。
// `_logged` 后缀表明这些是内部实现，不应被直接调用。
int _increase_reference_logged(void* node, const char* caller_func);
int _release_reference_logged(void* node, const char* caller_func);

// **原则**: 宏是接口的一部分，必须在头文件中定义。
// `__func__` 会在调用点（即包含此头文件的.c文件中）被正确地展开。
#define increase_reference(node) _increase_reference_logged(node, __func__)
#define release_reference(node) _release_reference_logged(node, __func__)

int mixfs_inode_free(mixfs_ino node_ino);
bool mixfs_dir_empty(mixfs_dinode_t* dinode);

int mixfs_create_node(mixfs_dinode_t* parant_node, mixfs_ino* sub_ino,
                      uint16_t mode, const char* name, size_t namelen);

#endif