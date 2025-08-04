#ifndef MIXFS_INODE_H  
#define MIXFS_INODE_H

#include <rtems/fs.h>
#include <rtems.h>
#include <rtems/thread.h>
#include <sys/stat.h>
#include <rtems/bdbuf.h>
#include <fcntl.h>


#include "hashtable.h"
#include "mixfs/mixfs.h"

#define MAX_MAPPING_TABLE_SIZE 50

#define F_INODE_SIZE 4096
#define F_INODE_BUFFER_SIZE (F_INODE_SIZE - sizeof(mixfs_inode_head_t))


/**
 * The time in the file system.
 */
typedef uint32_t mixfs_time;


typedef struct mixfs_inode_head_t{

  /**
    * The number of links to the inode.
    */
  uint16_t links;

  /**
   * The mode of the node. 
   */
  uint16_t mode;

  /**
   * The owner of the node.
   */
  uint32_t owner;

  /**
    * Amount of data held in the last block data.
    */
  uint16_t block_offset;

  /**
   * Number of blocks held by this file.
   */
  uint32_t block_count;

  /**
   * The access time. The last time the file was read.
   */
  mixfs_time atime;

  /**
   * The modified time. The last time the file was written too.
   */
  mixfs_time mtime;

  /**
   * The change time. The last time the inode was written too.
   */
  mixfs_time ctime;

  /**
   * The reference count. 
   */
  uint32_t reference_count;

  /**
   * The size of file .
   */
  off_t size;

  // /**
  //  * The reserved pointer .
  //  */
  // uint64_t next_hash_table;

} mixfs_inode_head_t;


// 数据inode里面的映射表项
typedef struct map_entry_t{
    uint32_t off;
    uint32_t lba;
} map_entry_t;


// 数据inode里面的映射表
typedef struct file_mapping_table_t{
    map_entry_t entries[MAX_MAPPING_TABLE_SIZE];
    uint32_t entry_count;
} file_mapping_table_t;



/**
 * The file inode.
 */
typedef struct mixfs_file_inode_t
{
 
  mixfs_inode_head_t inode_head;
  union
  {
    // FileMapping数组
    file_mapping_table_t mapping_table; // 文件映射表，包含多个 MapEntry_t 结构体的数组和计数器
    // 小文件直接存放数据
    char data_buffer[F_INODE_BUFFER_SIZE]; // 数据缓冲区，用于存储小文件的数据

  }data;

} mixfs_finode_t;



/**
 * The dir inode.
 */
typedef struct mixfs_dir_inode_t
{
  mixfs_inode_head_t inode_head;
  HashTable_t hash_table; // 哈希表结构体，包含多个 HashNode_t 结构体的数组和计数器

} mixfs_dinode_t;


#define MIXFS_GET_DINODE_PTR(_dino) ((mixfs_dinode_t* )_dino)
#define MIXFS_GET_FINODE_PTR(_fino) ((mixfs_finode_t* )_fino) 


 /* Return the file system structure given a path location.
 *
 * @param[in] _loc is a pointer to the path location.
 * @return mixfs_file_system_t*
 */
#define MIXFS_GET_FSINFO_STRUCTURE(_loc) \
  ((MixFsInfo*)((_loc)->mt_entry->fs_info))

/**
 * Get the ino from the I/O pointer.
 *
 * @param[in] _iop is the I/O pointer.
 * @return ino
 */
#define MIXFS_GET_IOP_INO(_iop) \
  ((intptr_t)(_iop)->pathinfo.node_access)

  
/**
 * Get the inode number (ino) given a path location.
 *
 * @param[in] _loc is a pointer to the path location.
 * @return MIXFS_ino The inode number in the path location.
 */
#define MIXFS_GET_PATHLOC_INO(_loc) \
  ((mixfs_ino) (intptr_t)((_loc)->node_access))


static inline mode_t mixfs_to_posix_mode(uint16_t mixfs_mode) {
    mode_t posix_mode = 0;

    // Convert file type (S_IFMT)
    if (mixfs_mode & S_IFDIR) { 
        posix_mode |= S_IFDIR;
    } else if (mixfs_mode & S_IFREG) { 
        posix_mode |= S_IFREG;
    } 
    // Add other types if your system supports them (S_IFBLK, S_IFCHR, S_IFLNK, etc.)
    // else if (mixfs_mode & S_IFBLK) { posix_mode |= S_IFBLK; }
    // else if (mixfs_mode & S_IFCHR) { posix_mode |= S_IFCHR; }
    // else if (mixfs_mode & S_IFLNK) { posix_mode |= S_IFLNK; }
    // else { posix_mode |= S_IFREG; } // Default to regular file if type not explicitly set

    // Convert permission bits (S_IRWXU, S_IRWXG, S_IRWXO)
    posix_mode |= (mixfs_mode & 0x1FF); // Assuming standard permission bits are directly mapped

    return posix_mode;
}

static inline uint16_t mixfs_get_dinode_mode(mixfs_dinode_t *dinode_ptr){
    if(dinode_ptr==NULL){
        errno = EINVAL;
        return 0;
    }
    return dinode_ptr->inode_head.mode;
}


static inline uint16_t mixfs_get_fnode_mode(mixfs_finode_t *fnode_ptr){
    if(fnode_ptr==NULL){
        errno = EINVAL;
        return 0;
    }
    return fnode_ptr->inode_head.mode;
}


ssize_t mixfs_dir_read(mixfs_dinode_t* dinode, rtems_libio_t *iop, void *buffer, size_t count);
void mixfs_dir_fstat(MixFsInfo *fs,  mixfs_dinode_t* dinode, struct stat* buf, mixfs_ino ino);

#endif