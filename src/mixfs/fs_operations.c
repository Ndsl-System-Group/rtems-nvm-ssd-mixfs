#include "fs_operations.h"

#include <stdbool.h>

#include "inode.h"
#include "mixfs.h"

// [回调函数 1] 判断当前节点是否为目录
static bool MixfsIsDirectory(rtems_filesystem_eval_path_context_t *ctx,
                             void *arg) {
  printf("==> VFS generic engine called our 'minifs_is_directory'.\n");
  rtems_filesystem_location_info_t *currentloc =
      rtems_filesystem_eval_path_get_currentloc(ctx);
  // 直接检查节点的模式位
  IMFS_jnode_t *node = (IMFS_jnode_t *)currentloc->node_access;
  printf("    -> Current node mode: %o\n", node->st_mode);
  return S_ISDIR(node->st_mode);
}

// [回调函数 2] 处理一个具体的token
static rtems_filesystem_eval_path_generic_status MixfsEvalToken(
    rtems_filesystem_eval_path_context_t *ctx, void *arg, const char *token,
    size_t tokenlen) {
  rtems_filesystem_location_info_t *currentloc =
      rtems_filesystem_eval_path_get_currentloc(ctx);
  MixFsInfo *mixfs_info = (MixFsInfo *)currentloc->mt_entry->fs_info;

  printf(
      "==> VFS generic engine called our 'minifs_eval_token' for token: "
      "'%.*s'\n",
      (int)tokenlen, token);

  // 我们的逻辑很简单：只在根目录下查找 "hello.txt"
  // 并且我们简化，不检查执行权限

  if (currentloc->node_access == &mixfs_info->root_dir->Node) {
    if (strncmp(token, "hello.txt", tokenlen) == 0 &&
        strlen("hello.txt") == tokenlen) {
      printf("    -> Matched 'hello.txt'. Updating location.\n");

      return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_CONTINUE;
    }
  }

  // 如果没有找到
  printf("    -> Token not found.\n");
  // 告诉通用引擎，没有找到这个条目
  return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;
}

static const rtems_filesystem_eval_path_generic_config kMixfsEvalConfig = {
    .is_directory = MixfsIsDirectory, .eval_token = MixfsEvalToken};

static void MixfsEvalPath(rtems_filesystem_eval_path_context_t *ctx) {
  // printf("==> minifs_eval_path called. Handing off to VFS generic
  // engine.\n");
  rtems_filesystem_eval_path_generic(ctx, NULL, &kMixfsEvalConfig);
}

// ****************************** Public API ******************************

// 定义ops表
const rtems_filesystem_operations_table kMixfsOps = {
    .lock_h = rtems_filesystem_default_lock,
    .unlock_h = rtems_filesystem_default_unlock,
    .eval_path_h = MixfsEvalPath,
    .are_nodes_equal_h =
        rtems_filesystem_default_are_nodes_equal,  // 借用IMFS的节点比较
    // ... 其他操作暂时设为不支持 ...
    .mknod_h = rtems_filesystem_default_mknod,
    .rmnod_h = rtems_filesystem_default_rmnod,
    .fchmod_h = IMFS_fchmod,  // 借用
    .chown_h = IMFS_chown,    // 借用
    .clonenod_h = rtems_filesystem_default_clonenode,
    .freenod_h = rtems_filesystem_default_freenode,
    .mount_h = rtems_filesystem_default_mount,
    .unmount_h = rtems_filesystem_default_unmount,
    .fsunmount_me_h = rtems_filesystem_default_fsunmount,
    .utimens_h = rtems_filesystem_default_utimens,
    .symlink_h = rtems_filesystem_default_symlink,
    .readlink_h = rtems_filesystem_default_readlink,
    .rename_h = rtems_filesystem_default_rename,
    .statvfs_h = rtems_filesystem_default_statvfs};