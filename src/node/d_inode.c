#include <dirent.h>
#include <rtems.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#include "mixfs/mixfs.h"
#include "inode.h"
#include "hashtable.h"
#include "dhashtable_chain.h"


ssize_t mixfs_dir_read(mixfs_dinode_t* dinode, rtems_libio_t *iop, void *buffer, size_t count) {
    size_t byte_read = 0;
    size_t global_index = iop->offset; // 全局偏移（可能超过 MAX_HASH_TABLE_SIZE）
    
    ht_chain_node_t* current_node = NULL; // 当前所在的hash表节点
    HashTable_t* current_table = NULL;
    size_t local_index = 0; // 当前 hash 表内的索引

    // 1. 确定从哪个 hash 表开始
    if (global_index < MAX_HASH_TABLE_SIZE) {
        current_node = NULL; // 还在 dinode 自带的 hash_table
        current_table = &dinode->hash_table;
        local_index = global_index;
    } else {
        size_t offset = global_index - MAX_HASH_TABLE_SIZE;
        current_node = dinode->ht_chain;
        while (current_node && offset >= MAX_HASH_TABLE_SIZE) {
            offset -= MAX_HASH_TABLE_SIZE;
            current_node = current_node->next;
        }
        if (!current_node) {
            return 0; // offset 超出范围，直接返回
        }
        current_table = &current_node->extra_hashtable;
        local_index = offset;
    }

    // 2. 遍历所有 hash 表
    while (current_table && byte_read + sizeof(struct dirent) <= count) {
        for (; local_index < MAX_HASH_TABLE_SIZE; local_index++) {
            HashNode_t *entry = &current_table->entries[local_index];
            if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO) {
                struct dirent dirent_tmp;
                memset(&dirent_tmp, 0, sizeof(struct dirent));

                dirent_tmp.d_ino = (ino_t)entry->ino;

                size_t max_len = NAME_MAX < MIXFS_FILENAME_MAX ? NAME_MAX : MIXFS_FILENAME_MAX;
                size_t copy_len = strlen(entry->name);
                if (copy_len > max_len) copy_len = max_len;

                memcpy(dirent_tmp.d_name, entry->name, copy_len);
                dirent_tmp.d_name[copy_len] = '\0';
                dirent_tmp.d_namlen = strlen(dirent_tmp.d_name);
                dirent_tmp.d_off = global_index;
                dirent_tmp.d_reclen = sizeof(struct dirent);
                dirent_tmp.d_type = S_ISDIR(entry->file_type) ? DT_DIR :
                                    (S_ISREG(entry->file_type) ? DT_REG : DT_UNKNOWN);

                memcpy(buffer, &dirent_tmp, sizeof(struct dirent));
                buffer += sizeof(struct dirent);
                byte_read += sizeof(struct dirent);
            }
            global_index++;
            if (byte_read + sizeof(struct dirent) > count) break; // 缓冲区满
        }

        // 3. 如果当前 hash 表读完了，切换到下一个
        local_index = 0;
        if (current_node == NULL) {
            current_node = dinode->ht_chain;
        } else {
            current_node = current_node->next;
        }
        current_table = current_node ? &current_node->extra_hashtable : NULL;
    }

    iop->offset = global_index;
    return byte_read;
}


void mixfs_dir_fstat(MixFsInfo *fs, mixfs_dinode_t* dinode, struct stat* buf, mixfs_ino ino){
  if(buf == NULL){
    errno = EFAULT; // Bad address
  }

  memset(buf,0,sizeof(struct stat));
  buf->st_dev = (dev_t)(uintptr_t)fs;       //TODO:将文件系统实例作为设备ID，需和nvm层确定，后面需要修改！！！
  buf->st_ino = ino;
  buf->st_mode = mixfs_to_posix_mode(dinode->inode_head.mode);
  buf->st_nlink = dinode->inode_head.links;
  buf->st_uid = dinode->inode_head.std_uid;
  buf->st_gid = dinode->inode_head.std_gid; 
  buf->st_size = dinode->inode_head.size;
  buf->st_blksize = 4096;                //TODO：需和nvm层确定，修改块大小
  buf->st_blocks = (dinode->inode_head.size + 512 - 1) / 512;  //占用的块数，暂定以512字节位单位   //TODO：需和nvm层确定，修改这个大小

  buf->st_atime   = dinode->inode_head.atime;
  buf->st_mtime   = dinode->inode_head.mtime;
  buf->st_ctime   = dinode->inode_head.ctime;
}


// 获取目录文件的目录项数量
int dinode_get_dirent_count(mixfs_dinode_t* dinode){
  int dirent_count = hashtable_get_entry_count(&dinode->hash_table);

  ht_chain_node_t* head = dinode->ht_chain;
  while(head != NULL){
    dirent_count += head->extra_hashtable.count;
    head = head->next;
  }

  return dirent_count;
}

// 获取目录文件可容纳的最大目录项数量
int dinode_get_sum_entries(mixfs_dinode_t* dinode){
  int sum_entries = MAX_HASH_TABLE_SIZE;

  ht_chain_node_t* head = dinode->ht_chain;
  while (head != NULL)
  {
    sum_entries += MAX_HASH_TABLE_SIZE;
    head = head->next;
  }
  
  return sum_entries;
}
