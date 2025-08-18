#ifndef MIXFS_F_INODE_H  
#define MIXFS_F_INODE_H

#include"node/inode.h"
#include"file_block/file_block.h"

/**
 * 分配一个 inode 编号并返回
 *
 * @param[in] fs
 * @param[out] ino 分配的新inode的 inode 编号.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_inode_alloc (MixFsInfo* fs,
                            mixfs_ino* ino);

/**
 * 释放一个 inode.
 *
 * @param[in] fs 
 * @param[in] ino 将释放的inode的 inode 编号.
 *
 * @retval 0 Successful operation.
 * @retval error_code An error occurred.
 */
int mixfs_file_inode_free (MixFsInfo* fs,
                           mixfs_ino  ino);


// /**
//  * 创建一个 inode，分配、初始化并向父目录添加一个条目
//  *
//  * @param[in] fs
//  * @param[in] parent is the parent inode number to add the directory entry to.
//  * @param[in] name is a pointer to the name of the directory entryinode
//  *             to create.
//  *
//  */
// int mixfs_file_inode_create (MixFsInfo*              fs,
//                              mixfs_ino               parent,
//                              const char*             name,
//                              size_t                  length,
//                              uint16_t                mode,
//                              uint16_t                links,
//                              uid_t                   uid,
//                              gid_t                   gid,
//                              mixfs_ino               ino);

// /**
//  * Delete the inode eraseing it and release the buffer to commit the write. You
//  * need to load the inode again if you wish to use it again.
//  *
//  * @param[in] fs is the file system.
//  * @param[in] handle is the inode handle to erase.
//  *
//  * @retval 0 Successful operation.
//  * @retval error_code An error occurred.
//  */
// int mixfs_file_inode_delete (MixFsInfo*  fs,
//                              mixfs_ino   ino);


static void mixfs_init_finode(mixfs_finode_t* finode_ptr, uint16_t mode);

static void mixfs_uinit_finode(mixfs_ino ino, uint16_t mode);

#endif