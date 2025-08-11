#include <rtems.h>
#include <stdbool.h>
#include <errno.h>

#include "inode.h"
#include "hashtable.h"

int mixfs_link(mixfs_ino parent_ino, mixfs_ino target_ino, const char* new_name, size_t new_name_len, bool link_dir){
    mixfs_dinode_t* parent_node = MIXFS_GET_DINODE_PTR(parent_ino);
    mixfs_inode_head_t* target_node_head = MIXFS_GET_INODE_HEAD_PTR(target_ino);

    // 如果不支持对目录创建硬链接，返回不支持
    if(!link_dir && S_ISDIR(mixfs_get_node_mode(target_node_head))){
        printf("mixfs_link: hard link to a directory is not support \n");
        return ENOTSUP;
    }

    int rc = add_entry(parent_node, (void *)target_ino, new_name, new_name_len);
    if(rc > 0){
        return rc;
    }

    uint16_t links = mixfs_get_links(target_node_head) + 1;
    mixfs_set_links(target_node_head, links);

    // 这里比较奇怪，不知道为啥修改的是parent_node的时间
    mixfs_node_set_atime_ctime_mtime(parent_node);
    return 0;
}