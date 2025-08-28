#include "inode.h"

#include <errno.h>
#include <rtems.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/lock.h>
#include <sys/time.h>

#include "dhashtable_chain.h"
#include "hashtable.h"
#include "mixfs/mixfs_info.h"
#include "node_manager/node_manager.h"

/**
 * @brief 检查给定的节点是否为目录。
 *
 * @param node 指向 inode 的通用指针。
 * @return true 如果节点是目录，false 如果节点不是目录或 node 为 NULL。
 *
 */
bool is_dir(void* node) {
  if (!node) {
    return false;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;
  if (S_ISDIR(node_head->mode))
    return true;
  else
    return false;
}

// 在dinode 里面查找某个目录项
// 如果不想接收 entry_off ，可以将该字段填NULL
mixfs_ino find_entry(mixfs_dinode_t* dir_node, const char* name,
                     uint32_t* entry_off) {
  mixfs_ino entry_ino;

  // 在 dinode 节点内部的 hash 表查找 ino 号
  entry_ino = find(&dir_node->hash_table, name, entry_off);
  if (entry_ino == EMPTY_INO) {
    // 如果在 dinode 节点内部的 hash 表找不到，那么就去扩展的 hash 表里面查找
    entry_ino = hashtable_chain_find_ino(dir_node->ht_chain, name, entry_off);
  }
  return entry_ino;
}

/**
 * @brief 在给定目录的哈希表中查找指定文件名的子节点 inode。
 *
 * @param dir_node      指向目录 inode 的指针，该 inode 包含目录项的哈希表。
 * @param token         要查找的子节点文件名（字符串）。
 * @param entry_node    指针的指针，用于存储找到的子节点 inode
 * 的通用指针（mixfs_dinode_t* 或 mixfs_finode_t*）。 函数成功时会将子节点 inode
 * 的地址存入此处。如果失败，则为 NULL。
 * @return              成功时返回 true，失败时返回 false 并设置 errno。
 *
 */
bool FindEntryInDirNode(mixfs_dinode_t* dir_node, void** entry_node,
                        const char* token, size_t tokenlen) {
  if (!dir_node) {
    printf("FindEntryInDirNode: dir_node==NULL\n");
    errno = EINVAL;
    return false;
  }

  if (!entry_node) {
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
  char name[MIXFS_FILENAME_MAX + 1];
  strncpy(name, token, tokenlen);
  name[tokenlen] = '\0';  // 确保字符串以 null 结尾

  mixfs_ino entry_ino = find_entry(
      dir_node, name, &entry_off);  // 在 dinode 节点内部的 hash 表查找 ino 号
  if (entry_ino == EMPTY_INO) {
    printf("FindEntryInDirNode: no token: %s\n", name);
    errno = ENOENT;
    return false;
  }

  // ino号转换成inode_head_t指针
  mixfs_inode_head_t* ptr = MIXFS_GET_INODE_HEAD_PTR(entry_ino);
  if (!ptr) {
    printf("FindEntryInDirNode: fail to get dinode_ptr\n");
    errno = EIO;
    return false;
  }

  if (S_ISDIR(ptr->mode)) {
    *entry_node = MIXFS_GET_DINODE_PTR(entry_ino);
  } else if (S_ISREG(ptr->mode)) {
    *entry_node = MIXFS_GET_FINODE_PTR(entry_ino);
  } else {
    printf("FindEntryInDirNode: file type not support \n");
    errno = ENOTSUP;
    return false;
  }

  return true;
}

/**
 * @brief 检查给 node 的模式 (mode) 中是否设置了特定的标志。
 *
 * @param node 指向通用 inode 的指针，通过转换成 node_head 从而访问 mode 。
 * @param flags  要检查的模式标志位（例如 S_IFDIR, S_IRUSR 等）。
 * @return true 如果 inode 的模式中设置了指定的标志，false 否则或 dinode 为
 * NULL。
 *
 */
bool check_flag(void* node, uint16_t flags) {
  if (!node) {
    printf("check_flag: node is NULL\n");
    errno = EINVAL;
    return false;
  }

  // 联调 8.28
  if (flags == 0) {
    return true;
  }

  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;
  return (node_head->mode & flags) != 0 ? true : false;
}

/**
 * @brief 从目录的哈希表中删除一个目录项。
 *
 * @param dir_node  指向父目录 inode 的指针。
 * @param entry_off 要删除的目录项在父目录哈希表中的索引。
 * @return 0 成功；非 0 失败，返回相应的errno。
 *
 */
int del_entry(mixfs_dinode_t* dir_node, uint32_t entry_off) {
  if (!dir_node) {
    printf("del_entry: dir_inode is NULL\n");
    return EINVAL;
  }

  int res = 0;

  // 当前的 dinode 目录项很可能超过了 MAX_HASH_TABLE_SIZE，去扩展的 hash
  // 表里面删除
  if (entry_off >= MAX_HASH_TABLE_SIZE) {
    res = hashtable_chain_del_by_off(&dir_node->ht_chain,
                                     entry_off - MAX_HASH_TABLE_SIZE);
    if (res) {  // 删除失败
      printf("del_entry: entry_off out of range \n");
      return res;
    }
    return 0;  // 删除成功
  }

  res = delete_by_off(&dir_node->hash_table, entry_off);
  if (res > 0) {
    if (res == ENOENT) {
      printf("del_entry: offset: %d has no entry \n", entry_off);
    } else {
      printf("del_entry: fail to delete entry , errno:%d \n", res);
    }
    return res;
  }

  return 0;
}

/**
 * @brief 向目录中添加一个新的目录项。
 *
 * @param dir_node  指向父目录 inode 的指针。
 * @param entry_node 指向要添加的子节点的通用指针（dinode 和 finode ）。
 * @param name      要添加的子文件/目录的名称。
 * @param namelen   名称的长度。
 * @return 0 成功；非 0 失败，返回相应的errno。
 *
 */
int add_entry(mixfs_dinode_t* dir_node, mixfs_ino entry_ino, const char* name,
              size_t namelen, uint16_t mode) {
  if (!dir_node) {
    printf("add_entry: dir_inode is NULL\n");
    return EINVAL;
  }

  if (name[0] == '\0') {
    printf("add_entry:name is empty \n");
    return EINVAL;
  }

  // 先查看扩展的链表上面是否存在这个目录项。
  uint32_t entry_off;
  mixfs_ino temp_ino = find_entry(dir_node, name, &entry_off);
  if (temp_ino != EMPTY_INO && temp_ino != DELETED_INO) {
    printf("add_entry: name: '%s' already exists\n", name);
    return EEXIST;
  }

  int res = insert(&dir_node->hash_table, name, namelen, entry_ino, mode);
  if (res != 0) {
    if (res == ENOSPC) {
      // dinode 内部的 hash 表存不下，那么存入扩展 hash表
      res = hashtable_chain_insert_entry(&dir_node->ht_chain, name, namelen,
                                         entry_ino, mode);
      return res;
    } else if (res == EEXIST) {
      printf("add_entry: name: '%s' already exists\n", name);
    } else {
      printf("add_entry: failed to insert '%s', err=%d\n", name, res);
    }
    return res;
  }
  return 0;
}

/**
 * @brief 更改文件或目录的模式（权限和类型）。
 *
 * @param node 指向要修改的 inode 的通用指针（dinode 和 finode ）。
 * @param mode 新的模式值（包含文件类型和权限）。
 * @return 0 成功，-1 失败并设置 errno。
 *
 */
int mixfs_fchomd(void* node, uint16_t mode) {
  if (!node) {
    printf("fchomd: invalid dinode pointer\n");
    errno = EINVAL;
    return -1;
  }
  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;

  node_head->mode = mode;

  // 最后修改 dinode 的时间
  mixfs_node_set_ctime(node_head);

  return 0;
}

/**
 * @brief 更改文件或目录的所有者和组ID。
 *
 * @param node  指向要修改的 inode 的通用指针（dinode 和 finode ）。
 * @param owner 新的用户ID。
 * @param group 新的组ID。
 * @return 0 成功，-1 失败并设置 errno。
 *
 */
int mixfs_chown(void* node, uint32_t owner, uint32_t group) {
  if (!node) {
    printf("mixfs_chown: invalid dinode pointer\n");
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

// **第1步: 创建底层的、带有上下文参数的日志函数**
// 它们不再直接被调用，而是作为宏的实现细节。
// `caller_func` 参数将由宏自动填充。
int _increase_reference_logged(void* node, const char* caller_func) {
  if (!node) {
    // 为了避免在日志函数内部产生副作用，我们不设置errno
    return EINVAL;
  }
  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;

  printf("[REF_COUNT] ++ INCREASE from %-20s | Node %p | Count %u -> %u\n",
         caller_func, node, node_head->reference_count,
         node_head->reference_count + 1);

  node_head->reference_count++;
  return 0;
}

int _release_reference_logged(void* node, const char* caller_func) {
  if (!node) {
    return EINVAL;
  }
  mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;

  printf("[REF_COUNT] -- RELEASE  from %-20s | Node %p | Count %u -> %u\n",
         caller_func, node, node_head->reference_count,
         node_head->reference_count - 1);

  if (node_head->reference_count == 0) {
    printf("[REF_COUNT] FATAL: Underflow detected by %s for node %p!\n",
           caller_func, node);
    // 在RTEMS中，你可能会触发一个断言或进入一个致命错误处理函数
    // For example: rtems_fatal_error_occurred(RTEMS_INTERNAL_ERROR);
    return EINVAL;
  }

  node_head->reference_count--;
  return 0;
}

// /**
//  * @brief 释放一个 inode 的内存引用计数。
//  *
//  * @param node 指向 inode 头部 (mixfs_inode_head_t) 的通用指针。
//  * @return 0 成功；非 0 失败，返回相应的errno。
//  *
//  */
// int release_reference(void* node) {
//   if (!node) {
//     printf("release_reference: invalid dinode pointer\n");
//     return EINVAL;
//   }

//   mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;

//   if (!node_head->reference_count) {
//     printf("release_reference: reference_count underflow or zero \n");
//     return EINVAL;
//   }

//   node_head->reference_count--;
//   return 0;
// }

// /**
//  * @brief 增加一个 inode 的内存引用计数。
//  *
//  * @param node 指向 inode 头部 (mixfs_inode_head_t) 的通用指针。
//  * @return 0 成功；非 0 失败，返回相应的errno。
//  *
//  */
// int increase_reference(void* node) {
//   if (!node) {
//     printf("release_reference: invalid dinode pointer\n");
//     return EINVAL;
//   }

//   mixfs_inode_head_t* node_head = (mixfs_inode_head_t*)node;

//   node_head->reference_count++;
//   return 0;
// }

static int mixfs_create_dinode(mixfs_ino* d_ino, uint16_t mode) {
  mixfs_ino ino = AllocDirNode();
  if (ino == EMPTY_INO || ino == DELETED_INO) {
    printf("mixfs_node_init: ino: %lu is invalid\n", ino);
    return EINVAL;
  }

  *d_ino = ino;
  mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(ino);
  memset(dinode_ptr, 0, sizeof(mixfs_dinode_t));

  dinode_ptr->inode_head.mode = mode;
  dinode_ptr->inode_head.links = 1;
  dinode_ptr->inode_head.reference_count = 0;
  dinode_ptr->inode_head.std_uid =
      geteuid();  // imfs使用getuid()，rfs使用geteuid ()
  dinode_ptr->inode_head.std_gid =
      getegid();  // imfs使用getgid()，rfs使用getegid ()
  dinode_ptr->inode_head.size = D_INODE_SIZE;  // TODO:待定

  dinode_ptr->ht_chain = NULL;

  // 获取当前时间
  mixfs_node_set_atime_ctime_mtime(&dinode_ptr->inode_head);

  create_hashtable(&dinode_ptr->hash_table);
  return 0;
}

static int mixfs_create_finode(mixfs_ino* f_ino, uint16_t mode) {
  mixfs_ino ino = AllocFileNode();
  if (ino == EMPTY_INO || ino == DELETED_INO) {
    printf("mixfs_node_init: ino: %lu is invalid\n", ino);
    return EINVAL;
  }

  *f_ino = ino;
  mixfs_finode_t* finode_ptr = MIXFS_GET_FINODE_PTR(ino);
  memset(finode_ptr, 0, sizeof(mixfs_finode_t));

  finode_ptr->inode_head.mode = mode;
  finode_ptr->inode_head.links = 1;
  finode_ptr->inode_head.reference_count = 0;
  finode_ptr->inode_head.std_uid =
      geteuid();  // imfs使用getuid()，rfs使用geteuid ()
  finode_ptr->inode_head.std_gid =
      getegid();                    // imfs使用getgid()，rfs使用getegid ()
  finode_ptr->inode_head.size = 0;  // TODO:待定
  finode_ptr->inode_head.block_count = 0;
  finode_ptr->inode_head.block_offset = 0;

  // 获取当前时间
  mixfs_node_set_atime_ctime_mtime(&finode_ptr->inode_head);

  // TODO: finode的私有数据初始化。比如说mapping table，data buffer
  for (int b = 0; b < FIRST_FINODE_TABLE_SIZE; b++)
    finode_ptr->data.mapping_table[b] = 0;
  return 0;
}

/**
 * @brief 初始化并创建新的文件系统节点（文件或目录）。
 *
 * @param parent_node 指向父目录 inode 的指针。
 * @param sub_ino     指向 mixfs_ino 类型的指针，用于向调用者返回新创建节点的
 * inode 号。
 * @param mode        新节点的模式，包含文件类型（S_IFDIR, S_IFREG 等）和权限。
 * @param name        新节点在父目录中的名称。
 * @param namelen     新节点名称的长度。
 * @return 0 成功；非 0 失败，返回相应的errno。
 *
 */
int mixfs_create_node(mixfs_dinode_t* parent_node,
                      mixfs_ino* sub_ino,  // 向调用者返回的inode号
                      uint16_t mode, const char* name, size_t namelen) {
  int rc = 0;

  if (!parent_node) {
    if (S_ISDIR(mode)) {  // 创建根目录节点
      mixfs_ino d_ino;
      rc = mixfs_create_dinode(&d_ino, mode);
      if (rc) {
        return rc;
      }
      if (sub_ino) *sub_ino = d_ino;

      mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(d_ino);
      int ret = add_entry(dinode_ptr, d_ino, ".", strlen("."), mode);
      if (!ret)  // 根目录的话应该指向自己,比较特殊
        ret = add_entry(dinode_ptr, d_ino, "..", strlen(".."), mode);
      if (ret) {  // 两个有一个不成功
        return ret;
      }
      mixfs_set_links(&dinode_ptr->inode_head, 2);
      return 0;
    } else {
      printf("mixfs_node_init: parent_node ptr is NULL \n");
      return EINVAL;
    }
  }

  if (!S_ISDIR(parent_node->inode_head.mode)) {
    printf("mixfs_node_init: parent_node is not dir\n");
    return ENOTDIR;
  }

  // 父目录里面已经存在了，不做处理
  uint32_t entry_off;
  if (find_entry(parent_node, name, &entry_off) != EMPTY_INO) {
    return EEXIST;
  }

  mixfs_ino parent_ino = MIXFS_GET_DINO_FROM_PTR(parent_node);

  if (S_ISDIR(mode)) {  // 初始化目录inode
    mixfs_ino d_ino;
    rc = mixfs_create_dinode(&d_ino, mode);
    if (rc) {
      return rc;
    }
    mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(d_ino);
    if (sub_ino) *sub_ino = d_ino;

    // 向新的dinode里面添加2个目录项
    int ret = add_entry(dinode_ptr, d_ino, ".", strlen("."), mode);
    if (!ret)
      ret = add_entry(dinode_ptr, parent_ino, "..", strlen(".."),
                      parent_node->inode_head.mode);
    if (ret) {  // 两个有一个不成功
      return ret;
    }

    // 向父目录里面添加我们刚刚创建的dinode目录项
    ret = add_entry(parent_node, d_ino, name, namelen, mode);
    if (ret) {
      return ret;
    }

    // 父目录的links++
    uint16_t links = mixfs_get_links(&parent_node->inode_head) + 1;
    mixfs_set_links(&parent_node->inode_head, links);

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parent_node->inode_head);
    return 0;
  } else if (S_ISREG(mode)) {  // 初始化文件inode
    mixfs_ino f_ino;
    rc = mixfs_create_finode(&f_ino, mode);
    if (rc) {
      return rc;
    }

    if (sub_ino) *sub_ino = f_ino;

    // 向父目录里面添加我们刚刚创建的dinode目录项
    int ret = add_entry(parent_node, f_ino, name, namelen, mode);
    if (ret) {
      return ret;
    }

    // 更新父目录的时间
    mixfs_node_set_atime_mtime(&parent_node->inode_head);
    return 0;
  } else {
    return ENOTSUP;
  }
}

/**
 * @brief 释放一个 inode 占用的所有资源（内存和数据块）。
 *
 * @param node_ino 要释放的 inode 号（NVM 地址）。
 * @return 0 成功；非 0 失败，返回相应的errno。
 *
 */
int mixfs_inode_free(mixfs_ino node_ino) {
  if (node_ino == EMPTY_INO || node_ino == DELETED_INO) {
    printf("mixfs_inode_free: ino: %lu is invalid\n", node_ino);
    return EINVAL;
  }

  mixfs_inode_head_t* node_head = MIXFS_GET_INODE_HEAD_PTR(node_ino);
  if (S_ISDIR(node_head->mode)) {  // 释放目录inode
    mixfs_dinode_t* dinode_ptr = MIXFS_GET_DINODE_PTR(node_ino);
    hashtable_chain_free(&dinode_ptr->ht_chain);
    FreeDirNode(dinode_ptr);
    return 0;
  } else if (S_ISREG(node_head->mode)) {  // 释放文件inode
    mixfs_finode_t* finode_ptr = MIXFS_GET_FINODE_PTR(node_ino);
    FreeFileNode(finode_ptr);
    return 0;
  } else {
    return ENOTSUP;
  }
}

/**
 * @brief 检查一个目录是否为空（即只包含 "." 和 ".."）。
 *
 * @param dinode 指向目录 inode 的指针。
 * @return true 如果目录为空，false 如果目录不为空或发生错误。
 *
 */
bool mixfs_dir_empty(mixfs_dinode_t* dinode) {
  if (!dinode) {
    errno = EINVAL;
    return false;
  }

  int dirent_count = dinode_get_dirent_count(dinode);
  if (dirent_count >= 3) {  // 除了 "." 和 ".." 还有其他目录项
    return false;
  }

  HashTable_t* table = &dinode->hash_table;  // 主hash表
  ht_chain_node_t* node = (ht_chain_node_t*)dinode->ht_chain;
  while (table) {
    for (uint16_t i = 0; i < MAX_HASH_TABLE_SIZE; i++) {
      HashNode_t* entry = &table->entries[i];

      if (entry->ino != EMPTY_INO && entry->ino != DELETED_INO) {
        // 忽略 "." 和 ".."
        if (strcmp(entry->name, ".") == 0 || strcmp(entry->name, "..") == 0) {
          continue;
        }
        return false;  // 找到非 "." 和 ".." 的有效目录项
      }
    }
    if (node == NULL) {
      return true;
    } else {
      table = &node->extra_hashtable;
      node = node->next;  // 遍历扩展hash表
    }
  }

  return true;  // 没有有效目录项
}
