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
    size_t global_index = iop->offset; // 当前全局偏移
    ht_chain_node_t* current_node = NULL;
    HashTable_t* current_table = NULL;
    size_t local_index = 0;

    // 1. 找到起始哈希表和局部索引
    if (global_index < MAX_HASH_TABLE_SIZE) {
        current_node = NULL;
        current_table = &dinode->hash_table;
        local_index = global_index;
    } else {
        size_t offset = global_index - MAX_HASH_TABLE_SIZE;
        current_node = dinode->ht_chain;
        while (current_node && offset >= MAX_HASH_TABLE_SIZE) {
            offset -= MAX_HASH_TABLE_SIZE;
            current_node = current_node->next;
        }
        if (!current_node) return 0;
        current_table = &current_node->extra_hashtable;
        local_index = offset;
    }

    // 2. 遍历所有哈希表
    while (current_table && byte_read + sizeof(struct dirent) <= count) {
        for (; local_index < MAX_HASH_TABLE_SIZE; local_index++, global_index++) {
            HashNode_t *entry = &current_table->entries[local_index];
            if (entry->ino == EMPTY_INO || entry->ino == DELETED_INO) {
                continue; // 跳过空条目
            }

            // 写入 dirent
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

            // 3. 更新 iop->offset 到下一个非空条目
            size_t tmp_local = local_index + 1;
            size_t tmp_global = global_index + 1;
            HashTable_t* tmp_table = current_table;
            ht_chain_node_t* tmp_node = current_node;

            while (tmp_table) {
                while (tmp_local < MAX_HASH_TABLE_SIZE) {
                    HashNode_t* tmp_entry = &tmp_table->entries[tmp_local];
                    if (tmp_entry->ino != EMPTY_INO && tmp_entry->ino != DELETED_INO) {
                        iop->offset = tmp_global;
                        goto next_entry_found;
                    }
                    tmp_local++;
                    tmp_global++;
                }
                tmp_local = 0;
                if (tmp_node == NULL) {
                    tmp_node = dinode->ht_chain;
                } else {
                    tmp_node = tmp_node->next;
                }
                tmp_table = tmp_node ? &tmp_node->extra_hashtable : NULL;
            }

            // 遍历结束，没有下一个非空条目
            iop->offset = tmp_global;
        next_entry_found:
            if (byte_read + sizeof(struct dirent) > count) {
                return byte_read;
            }
        }

        // 切换到下一个 hash 表
        local_index = 0;
        if (current_node == NULL) {
            current_node = dinode->ht_chain;
        } else {
            current_node = current_node->next;
        }
        current_table = current_node ? &current_node->extra_hashtable : NULL;
    }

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
  if (!dinode) return 0;

  int dirent_count = hashtable_get_entry_count(&dinode->hash_table);

  ht_chain_node_t* head = dinode->ht_chain;
  while(head != NULL){
    dirent_count += hashtable_get_entry_count(&head->extra_hashtable);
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
