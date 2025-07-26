#include "minifs.h"

// [回调函数 1] 判断当前节点是否为目录
static bool minifs_is_directory(
    rtems_filesystem_eval_path_context_t *ctx,
    void *arg
)
{
    printf("==> VFS generic engine called our 'minifs_is_directory'.\n");
    rtems_filesystem_location_info_t *currentloc = rtems_filesystem_eval_path_get_currentloc(ctx);
    // 直接检查节点的模式位
    IMFS_jnode_t *node = (IMFS_jnode_t *)currentloc->node_access;
    printf("    -> Current node mode: %o\n", node->st_mode);
    return S_ISDIR(node->st_mode);
}

// [回调函数 2] 处理一个具体的token
static rtems_filesystem_eval_path_generic_status minifs_eval_token(
    rtems_filesystem_eval_path_context_t *ctx,
    void *arg,
    const char *token,
    size_t tokenlen
)
{
    rtems_filesystem_location_info_t *currentloc = rtems_filesystem_eval_path_get_currentloc(ctx);
    minifs_fs_info_t *fs_info = (minifs_fs_info_t *)currentloc->mt_entry->fs_info;
    
    printf("==> VFS generic engine called our 'minifs_eval_token' for token: '%.*s'\n", (int)tokenlen, token);

    // 我们的逻辑很简单：只在根目录下查找 "hello.txt"
    // 并且我们简化，不检查执行权限

    if (currentloc->node_access == &fs_info->root_dir.Node) {
        if (strncmp(token, "hello.txt", tokenlen) == 0 && strlen("hello.txt") == tokenlen) {
            printf("    -> Matched 'hello.txt'. Updating location.\n");
            
            // 找到节点，更新当前位置
            currentloc->node_access = &fs_info->hello_file.File.Node;
            // 【【关键模仿】】
            // 我们需要手动设置正确的 handlers，因为我们的文件节点不是目录
            currentloc->handlers = &minifs_file_handlers;
            
            // IMFS返回CONTINUE或DONE，我们简化处理。
            // 只要找到了，就让VFS引擎继续。如果路径已经走完，VFS引擎的循环自己会结束。
            // 所以返回CONTINUE是安全的。
            return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_CONTINUE;
        }
    }
    
    // 如果没有找到
    printf("    -> Token not found.\n");
    // 告诉通用引擎，没有找到这个条目
    return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;
}

// [配置结构] 将我们的回调函数打包
static const rtems_filesystem_eval_path_generic_config minifs_eval_config = {
    .is_directory = minifs_is_directory,
    .eval_token = minifs_eval_token
};

// [我们的主eval_path函数] - 像IMFS一样，做一个简单的包装器
static void minifs_eval_path(rtems_filesystem_eval_path_context_t *ctx)
{
    // printf("==> minifs_eval_path called. Handing off to VFS generic engine.\n");
    rtems_filesystem_eval_path_generic(ctx, NULL, &minifs_eval_config);
}


// 定义ops表
const rtems_filesystem_operations_table minifs_ops = {
    .lock_h = rtems_filesystem_default_lock,
    .unlock_h = rtems_filesystem_default_unlock,
    .eval_path_h = minifs_eval_path,
    .are_nodes_equal_h = rtems_filesystem_default_are_nodes_equal, // 借用IMFS的节点比较
    // ... 其他操作暂时设为不支持 ...
    .mknod_h = rtems_filesystem_default_mknod,
    .rmnod_h = rtems_filesystem_default_rmnod,
    .fchmod_h = IMFS_fchmod, // 借用
    .chown_h = IMFS_chown,   // 借用
    .clonenod_h = rtems_filesystem_default_clonenode,
    .freenod_h = rtems_filesystem_default_freenode,
    .mount_h = rtems_filesystem_default_mount,
    .unmount_h = rtems_filesystem_default_unmount,
    .fsunmount_me_h = rtems_filesystem_default_fsunmount,
    .utimens_h = rtems_filesystem_default_utimens,
    .symlink_h = rtems_filesystem_default_symlink,
    .readlink_h = rtems_filesystem_default_readlink,
    .rename_h = rtems_filesystem_default_rename,
    .statvfs_h = rtems_filesystem_default_statvfs
};