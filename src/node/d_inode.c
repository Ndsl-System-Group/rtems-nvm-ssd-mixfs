#include <dirent.h>
#include <rtems.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/time.h>
#include <stdbool.h>
#include <sys/lock.h>

#include "mixfs/mixfs.h"
#include "inode.h"
#include "hashtable.h"
#include "node_id_manager/node_id_manager.h"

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


bool is_dir(void* node){
  if(!node){
    return false;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t *)node;
  if(S_ISDIR(node_head->mode))
    return true;
  else
    return false;
}



bool FindEntryInDirNode(mixfs_dinode_t* dir_node, void** entry_node, char* token) {
  if(!dir_node){
    printf("FindEntryInDirNode: dir_node==NULL\n");
    errno = EINVAL;
    return false;
  }

  if(!entry_node){
    printf("FindEntryInDirNode: entry_node==NULL\n");
    errno = EINVAL;
    return false;
  }

  if (!token || token[0] == '\0') {
    printf("FindEntryInDirNode: token is NULL or empty\n");
    errno = EINVAL;
    return false;
  }

  uint32_t entry_off;
  // mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)entry_node;
  mixfs_ino entry_ino = find(&dir_node->hash_table, token, &entry_off);   //找到ino号
  if(entry_ino == EMPTY_INO){
    printf("FindEntryInDirNode: no token: %s\n",token);
    errno = ENOENT;
    return false;
  }

  //ino号转换成inode_head_t指针
  mixfs_inode_head_t* ptr = MIXFS_GET_INODE_HEAD_PTR(entry_ino);  
  if(!ptr){
    printf("FindEntryInDirNode: fail to get dinode_ptr\n");
    errno = EIO;
    return false;
  }

  if(S_ISDIR(ptr->mode)){
    *entry_node = MIXFS_GET_DINODE_PTR(entry_ino);
  }
  else if(S_ISREG(ptr->mode)){
    *entry_node = MIXFS_GET_FINODE_PTR(entry_ino);
  }
  else{
    printf("FindEntryInDirNode: file type not support \n");
    return false;
  }

  return true;
}



bool check_flag(mixfs_dinode_t* dinode, uint16_t flags){
  if(!dinode){
    printf("check_flag: dinode is NULL\n");
    errno = EINVAL;
    return false;
  }

  if(!S_ISDIR(mixfs_get_dinode_mode(dinode))){
    printf("check_flag: dinode is not a dir\n");
    errno = ENOTDIR;
    return false;
  }

  return (dinode->inode_head.mode & flags) != 0 ? true : false;
}



int del_entry(mixfs_dinode_t* dir_node,  uint32_t entry_off){
  if(!dir_node){
    printf("del_entry: dir_inode is NULL\n");
    errno = EINVAL;
    return -1;
  }

  if(entry_off >= MAX_HASH_TABLE_SIZE){
    printf("del_entry: entry_off out of range \n");
    errno = EINVAL;
    return -1;
  }

  int res = delete_by_off(&dir_node->hash_table, entry_off);
  if(res < 0){
    if(res == -ENOENT){
      printf("del_entry: offset: %d has no entry \n",entry_off);
    }
    else{
      printf("del_entry: fail to delete entry , errno:%d \n", res);
    }
    errno = -res;
    return -1;
  }

  return 0;
}


int add_entry(mixfs_dinode_t* dir_node,  void* entry_node,  const char *name, size_t namelen){
  if(!dir_node){
    printf("add_entry: dir_inode is NULL\n");
    errno = EINVAL;
    return -1;
  }

  if(!entry_node){
    printf("add_entry: entry_node is NULL \n");
    errno = EINVAL;
    return -1;
  }

  if(name[0] == '\0'){
    printf("add_entry:name is empty \n");
    errno = EINVAL;
    return -1;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)entry_node;
  int res = insert(&dir_node->hash_table,
                   name,
                   namelen, 
                   MIXFS_GET_INO_FROM_HEAD_PTR(node_head), 
                   node_head->mode);
  if(res < 0){
    if (res == -EEXIST) {
      errno = EEXIST;
      printf("add_entry: name: '%s' already exists\n", name);
    } else {
      errno = EIO;
      printf("add_entry: failed to insert '%s', err=%d\n", name, res);
    }
    return -1;
  }

  return 0;
}



int mixfs_fchomd(void* node, uint16_t mode){
  if(!node){
    printf( "fchomd: invalid dinode pointer\n");
    errno = EINVAL;
    return -1;
  }
  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;  

  node_head->mode = mode;

  // 最后修改 dinode 的时间
  mixfs_node_set_ctime(node_head);

  return 0;
}


int mixfs_chown(void* node, uint32_t owner, uint32_t group){
  if(!node){
    printf( "mixfs_chown: invalid dinode pointer\n");
    errno = EINVAL;
    return -1;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node; 

  node_head->std_uid = owner;
  node_head->std_gid = group;

  // 最后修改 dinode 的时间
  mixfs_node_set_ctime(node_head);
  
  return 0;
}


int release_reference(void* node){
    if(!node){
    printf( "release_reference: invalid dinode pointer\n");
    errno = EINVAL;
    return -1;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node; 

  if(!node_head->reference_count){
    printf("release_reference: reference_count underflow or zero \n");
    errno = EINVAL;
    return -1;
  }
  node_head->reference_count--;
  return 0;
}


static void mixfs_init_dinode(mixfs_dinode_t* dinode_ptr, uint16_t mode){
  memset(dinode_ptr, 0, sizeof(mixfs_dinode_t));
  dinode_ptr->inode_head.mode = mode;

  dinode_ptr->inode_head.links = 1;  // "." 和 parent。rfs和imfs都写的1
  dinode_ptr->inode_head.reference_count = 0;
  dinode_ptr->inode_head.std_uid = geteuid();  //imfs使用getuid()，rfs使用geteuid ()
  dinode_ptr->inode_head.std_gid = getegid();  //imfs使用getgid()，rfs使用getegid ()
  dinode_ptr->inode_head.size = D_INODE_SIZE;  //TODO:待定

  //获取当前时间
  mixfs_node_set_atime_ctime_mtime(&dinode_ptr->inode_head);

  create_hashtable(&dinode_ptr->hash_table);

}


static void mixfs_init_finode(mixfs_finode_t* finode_ptr, uint16_t mode){
  memset(finode_ptr, 0, sizeof(mixfs_finode_t));
  finode_ptr->inode_head.mode = mode;

  finode_ptr->inode_head.links = 1; 
  finode_ptr->inode_head.reference_count = 0;
  finode_ptr->inode_head.std_uid = geteuid();  //imfs使用getuid()，rfs使用geteuid ()
  finode_ptr->inode_head.std_gid = getegid();  //imfs使用getgid()，rfs使用getegid ()
  finode_ptr->inode_head.size = D_INODE_SIZE;  //TODO:待定

  //获取当前时间
   mixfs_node_set_atime_ctime_mtime(&finode_ptr->inode_head);

  // TODO: finode的私有数据初始化。比如说mapping table，data buffer
}

/**
 * @brief 创建一个inode，并返回它的ino号
 * 
 * @param sub_ino: 向调用者返回的inode号
 */
int mixfs_create_node(
  mixfs_dinode_t* parant_node,
  mixfs_ino       *sub_ino,  // 向调用者返回的inode号
  uint16_t        mode,   
  const char      *name, 
  size_t          namelen)
  {
  if(!parant_node){
    printf("mixfs_node_init: parent_node ptr is NULL \n");
    errno = EINVAL;
    return -1;
  }

  if(!S_ISDIR(parant_node->inode_head.mode)){
    printf("mixfs_node_init: parent_node is not dir\n");
    errno = ENOTDIR;
    return -1;
  }

  mixfs_ino parent_ino = MIXFS_GET_DINO_FROM_PTR(parant_node);

  if(S_ISDIR(mode)){  // 初始化目录inode
    mixfs_ino ino = AllocDirNodeID();
    if(ino == EMPTY_INO || ino == DELETED_INO){
      printf("mixfs_node_init: ino: %lu is invalid\n", ino);
      errno = EINVAL;
      return -1;
    }

    *sub_ino = ino;
    mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(ino);
    mixfs_init_dinode(dinode_ptr, mode);

    // 向新的dinode里面添加2个目录项
    int ret=insert(&dinode_ptr->hash_table, ".", strlen("."), ino, S_IFDIR);
    if (!ret)
      ret=insert(&dinode_ptr->hash_table, "..", strlen(".."), parent_ino, S_IFDIR);
    if(ret){ //两个有一个不成功
      errno = EIO;
      return -1;
    }

    // 向父目录里面添加我们刚刚创建的dinode目录项
    ret= insert(&parant_node->hash_table, name, namelen, ino, S_IFDIR);
    if(ret){
      errno = EIO;
      return -1;
    }

    // 父目录的links++
    parant_node->inode_head.links++;

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parant_node->inode_head);
    return 0;

  }
  else if(S_ISREG(mode)){ //初始化文件inode
    mixfs_ino ino = AllocFileNodeID();
    if(ino == EMPTY_INO || ino == DELETED_INO){
      printf("mixfs_node_init: ino: %lu is invalid\n", ino);
      errno = EINVAL;
      return -1;
    }

    *sub_ino = ino;
    mixfs_finode_t* fnode_ptr = MIXFS_GET_FINODE_PTR(ino);
    mixfs_init_finode(fnode_ptr, mode);

    // 向父目录里面添加我们刚刚创建的dinode目录项
    int ret= insert(&parant_node->hash_table, name, namelen, ino, S_IFREG);
    if(ret){
      errno = EIO;
      return -1;
    }

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parant_node->inode_head);
    return 0;
  }
  else{
    errno = EINVAL;
    return -1;
  }
}