#include <rtems.h>
#include <stdbool.h>
#include <errno.h>

#include "inode.h"
#include "hashtable.h"
#include "link.h"

int mixfs_link(
    mixfs_ino parent_ino, 
    mixfs_ino target_ino, 
    const char* new_name, 
    size_t new_name_len, 
    bool link_dir)
{
    mixfs_dinode_t* parent_node = MIXFS_GET_DINODE_PTR(parent_ino);
    mixfs_inode_head_t* target_node_head = MIXFS_GET_INODE_HEAD_PTR(target_ino);

    // 如果不支持对目录创建硬链接，返回不支持
    if(!link_dir && S_ISDIR(mixfs_get_node_mode(target_node_head))){
        printf("mixfs_link: hard link to a directory is not support \n");
        return ENOTSUP;
    }

    int rc = add_entry(parent_node, target_ino, new_name, new_name_len, target_node_head->mode);
    if(rc > 0){
        return rc;
    }

    uint16_t links = mixfs_get_links(target_node_head) + 1;
    mixfs_set_links(target_node_head, links);

    // 这里比较奇怪，不知道为啥修改的是parent_node的时间
    mixfs_node_set_atime_ctime_mtime(parent_node);
    return 0;
}


int mixfs_ulink(
    mixfs_ino parent_ino, 
    mixfs_ino target_ino, 
    uint32_t entry_off,
    mixfs_unlink_dir_modes dir_mode) 
{
    mixfs_dinode_t* parent_node = MIXFS_GET_DINODE_PTR(parent_ino);
    mixfs_inode_head_t* target_node_head = MIXFS_GET_INODE_HEAD_PTR(target_ino);
    bool dir = S_ISDIR(mixfs_get_node_mode(target_node_head));
    uint16_t links;
    int rc = 0;

    if(dir){
        mixfs_dinode_t* dinode = MIXFS_GET_DINODE_PTR(target_ino);
        switch (dir_mode)
        {
        case mixfs_unlink_dir_denied:
            return EISDIR;

        case mixfs_unlink_dir_if_empty:
            bool empty  = mixfs_dir_empty(dinode);
            if(!empty){
                return ENOTEMPTY;
            }
            break;

        default:
            break;
        }
    }

    rc = del_entry(parent_node, entry_off);
    if(rc){
        return rc;
    }

    links = mixfs_get_links(target_node_head);
    if(links > 1){
        links --;
        mixfs_set_links(target_node_head, links);
    }
    else{
        rc = mixfs_inode_free(target_ino);
        if( rc ){
            return rc;
        }

        if(dir){    //如果被删除的是目录节点，父目录的硬链接数-1
            links = mixfs_get_links(&parent_node->inode_head);
            if(links > 1)
                links --;
           mixfs_set_links(&parent_node->inode_head, links);
        }
    }

    mixfs_node_set_atime_mtime(&parent_node->inode_head);
    return rc;
}