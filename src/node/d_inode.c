#include <dirent.h>
#include <rtems.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#include "mixfs/mixfs.h"
#include "inode.h"
#include "hashtable.h"

ssize_t mixfs_dir_read(mixfs_dinode_t* dinode, rtems_libio_t *iop, void *buffer, size_t count){

  int current_hash_index=iop->offset; 
  size_t byte_read = 0;
   
  for(int i = current_hash_index; i < MAX_HASH_TABLE_SIZE && (byte_read + sizeof(struct dirent))<= count; i++){
    struct dirent* dirent_ptr=malloc(sizeof(struct dirent));
    HashNode_t *entry = &dinode->hash_table.entries[i];

    if(entry->ino != EMPTY_INO && entry->ino != DELETED_INO){
      memset(dirent_ptr, 0, sizeof(struct dirent));
      
      //转换成posix对应的dirent
      dirent_ptr->d_ino=(ino_t)entry->ino;
      
      size_t max_len = NAME_MAX < MIXFS_FILENAME_MAX? \
                NAME_MAX:MIXFS_FILENAME_MAX; // 确保不会拷贝超出 NAME_MAX
      size_t copy_len=strlen(entry->name);
      if(copy_len > max_len)  copy_len=max_len;

      memset(dirent_ptr->d_name, 0, sizeof(dirent_ptr->d_name));
      memcpy(dirent_ptr->d_name, entry->name, copy_len);
      dirent_ptr->d_name[copy_len] = '\0'; // Ensure null termination
      
      dirent_ptr->d_namlen = strlen(dirent_ptr->d_name);
      dirent_ptr->d_off = i+1;
      dirent_ptr->d_reclen=sizeof(struct dirent);
      dirent_ptr->d_type = S_ISDIR(entry->file_type) ? DT_DIR \
                          :( S_ISREG(entry->file_type) ? DT_REG : DT_UNKNOWN);
      // printf("After assignments, in function mixfs_dir_read(), dirent_ptr->d_ino: %lu, dirent_ptr->d_name:: %s, dirent_ptr->d_off: %ld, dirent_ptr->d_type: %s, dirent_ptr->d_reclen: %d, dirent_ptr->d_namlen: %u\n",\
      //        (unsigned long)dirent_ptr->d_ino, dirent_ptr->d_name, (long)dirent_ptr->d_off, \
      //        (dirent_ptr->d_type == DT_DIR ? "DIR" : ( dirent_ptr->d_type == DT_REG ? "FILE" : "UNKNOWN")),
      //        dirent_ptr->d_reclen, dirent_ptr->d_namlen
      // );
      
      memcpy(buffer, dirent_ptr, sizeof(struct dirent));
      free(dirent_ptr);
      buffer += sizeof(struct dirent);
      byte_read += sizeof(struct dirent);
    }
    iop->offset = i+1;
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

