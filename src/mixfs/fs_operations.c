#include "fs_operations.h"

#include <stdbool.h>
#include <sys/stat.h>

#include "mixfs_info.h"
#include "node/inode.h"
#include "node/link.h"
#include "ssd_free_block_manager/ssd_free_block_manager.h"

// 定义一个日志前缀，便于识别
#define MIXFS_EVAL_LOG "[MixFS Eval] "

// **原则**: 日志应提供足够的上下文来重现状态。
// 这个函数将 ctx 的核心字段可视化。
static void LogEvalPathContext(const char *event,
                               rtems_filesystem_eval_path_context_t *ctx) {
  printf("--- Ctx Log at: %-25s ---\n", event);

  // 打印剩余路径
  if (ctx->path != NULL && ctx->pathlen > 0) {
    printf("  - Path Rem.: '%.*s' (len=%zu)\n", (int)ctx->pathlen, ctx->path,
           ctx->pathlen);
  } else {
    printf("  - Path Rem.: [EMPTY]\n");
  }

  // 打印当前Token
  if (ctx->token != NULL && ctx->tokenlen > 0) {
    printf("  - Token    : '%.*s' (len=%zu)\n", (int)ctx->tokenlen, ctx->token,
           ctx->tokenlen);
  } else {
    printf("  - Token    : [NULL]\n");
  }

  // 打印当前位置
  if (ctx->currentloc.node_access != NULL) {
    printf("  - Current  : Node @ %p\n", ctx->currentloc.node_access);
  } else {
    printf("  - Current  : [NULL Location]\n");
  }

  // 打印关键标志 (可以根据需要添加更多)
  printf("  - Flags    : [ %s%s%s]\n",
         (ctx->flags & RTEMS_FS_MAKE) ? "MAKE " : "",
         (ctx->flags & RTEMS_FS_EXCLUSIVE) ? "EXCLUSIVE " : "",
         (ctx->flags & RTEMS_FS_FOLLOW_SYM_LINK) ? "FOLLOW_LINK " : "");

  printf("--------------------------------------------------\n");
}

// ****************************** Private API ******************************

void MixfsInstanceLock(const rtems_filesystem_mount_table_entry_t *mt_entry) {
  MixFsInfo *mixfs_info = mt_entry->fs_info;
  MixfsLock(mixfs_info);
}

void MixfsInstanceUnlock(const rtems_filesystem_mount_table_entry_t *mt_entry) {
  MixFsInfo *mixfs_info = mt_entry->fs_info;
  MixfsUnlock(mixfs_info);
}

static bool MixfsIsDirectory(rtems_filesystem_eval_path_context_t *ctx,
                             void *arg) {
  rtems_filesystem_location_info_t *currentloc =
      rtems_filesystem_eval_path_get_currentloc(ctx);
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)currentloc->node_access;

  // 记录检查和结果
  bool is_dir_result = is_dir(node);
  printf(MIXFS_EVAL_LOG "is_directory() 检查节点 %p -> %s\n", (void *)node,
         is_dir_result ? "是目录" : "不是目录");

  return is_dir(node);
}

static rtems_filesystem_eval_path_generic_status MixfsEvalToken(
    rtems_filesystem_eval_path_context_t *ctx, void *arg, const char *token,
    size_t tokenlen) {
  LogEvalPathContext("Enter MixfsEvalToken", ctx);

  // 使用 "%.*s" 来安全地打印token，因为它不是以null结尾的
  printf(MIXFS_EVAL_LOG "eval_token() 正在查找 '%.*s' (长度=%zu)\n",
         (int)tokenlen, token, tokenlen);

  rtems_filesystem_location_info_t *currentloc =
      rtems_filesystem_eval_path_get_currentloc(ctx);
  MixFsInfo *mixfs_info = (MixFsInfo *)currentloc->mt_entry->fs_info;
  mixfs_inode_head_t *dir_node_head =
      (mixfs_inode_head_t *)currentloc->node_access;
  mixfs_dinode_t *dir_node = MIXFS_GET_DINODE_PTR(dir_node_head);

  printf(MIXFS_EVAL_LOG "  - 在目录节点中: %p\n", (void *)dir_node_head);

  int eval_flags = rtems_filesystem_eval_path_get_flags(ctx);

  if (!check_flag(dir_node_head, eval_flags)) {
    printf(MIXFS_EVAL_LOG "  - 权限检查失败 (check_flag)\n");
    printf(MIXFS_EVAL_LOG "  - 返回: GENERIC_NO_ENTRY\n");
    return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;
  }
  printf(MIXFS_EVAL_LOG "  - 权限检查通过\n");

  void *looking_node = NULL;
  if (!FindEntryInDirNode(dir_node, &looking_node, token, tokenlen)) {
    printf(MIXFS_EVAL_LOG "  - 在目录中 未找到 '%.*s'\n", (int)tokenlen, token);
    printf(MIXFS_EVAL_LOG "  - 返回: GENERIC_NO_ENTRY\n");
    return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;
  }
  printf(MIXFS_EVAL_LOG "  - 找到条目 '%.*s' -> 指向节点 %p\n", (int)tokenlen,
         token, looking_node);

  rtems_filesystem_eval_path_clear_token(ctx);

  if (release_reference(dir_node)) {
    printf(MIXFS_EVAL_LOG " - 父节点减少引用计数失败\n");
  };
  if (increase_reference(looking_node)) {
    printf(MIXFS_EVAL_LOG " - 子节点增加引用计数失败\n");
  };
  currentloc->node_access = looking_node;
  if (is_dir(looking_node)) {
    currentloc->handlers = &mixfs_dir_handlers;
  } else {
    currentloc->handlers = &mixfs_file_handlers;
  }

  // TODO(): 符号链接处理
  // bool is_link = IsLink(entry_node);
  // rtems_filesystem_eval_path_recursive(ctx, target_path,
  // strlen(target_path));

  // TODO(): 挂载点处理
  // bool is_mount = IsMount(entry_node)
  // rtems_filesystem_eval_path_restart(ctx, &fs2_root_loc);

  rtems_filesystem_eval_path_generic_status status =
      RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_DONE;
  if (rtems_filesystem_eval_path_has_path(ctx)) {
    if (is_dir(looking_node)) {
      status = RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_CONTINUE;
    } else {
      rtems_filesystem_eval_path_error(ctx, ENOTDIR);
    }
  }

  LogEvalPathContext("Exit MixfsEvalToken", ctx);

  // 在返回之前，打印最终状态
  printf(MIXFS_EVAL_LOG "  - Path remaining: %s\n",
         rtems_filesystem_eval_path_has_path(ctx) ? "Yes" : "No");
  printf(
      MIXFS_EVAL_LOG "  - Returning: %s\n",
      status == RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_DONE ? "DONE" : "CONTINUE");
}

static const rtems_filesystem_eval_path_generic_config kMixfsEvalConfig = {
    .is_directory = MixfsIsDirectory, .eval_token = MixfsEvalToken};

static void MixfsEvalPath(rtems_filesystem_eval_path_context_t *ctx) {
  rtems_filesystem_eval_path_generic(ctx, NULL, &kMixfsEvalConfig);
}

int MixFsMknod(const rtems_filesystem_location_info_t *parentloc,
               const char *name, size_t namelen, mode_t mode, dev_t dev) {
  mixfs_inode_head_t *parent_node =
      (mixfs_inode_head_t *)parentloc->node_access;

  // **日志注入**
  printf("\n--- Mknod Log ---\n");
  printf("  - Parent Node: %p\n", parent_node);
  printf("  - New Name   : '%.*s' (len=%zu)\n", (int)namelen, name, namelen);
  printf("  - New Mode   : %o (octal)\n", mode);
  printf("-----------------\n");

  int flags = S_IRWXU;
  if (!check_flag(parent_node, flags)) {
    return -EACCES;
  }

  // TODO(): 应先转换成 ino 再换成 指针
  mixfs_dinode_t *parent_dnode = MIXFS_GET_DINODE_PTR(parent_node);
  if (mixfs_create_node(parent_dnode, NULL, mode, name, namelen) != 0) {
    return -ENOMEM;
  }

  return 0;
}

int MixfsRmnod(const rtems_filesystem_location_info_t *parentloc,
               const rtems_filesystem_location_info_t *loc) {
  mixfs_inode_head_t *parent_node =
      (mixfs_inode_head_t *)parentloc->node_access;
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;

  int flags = S_IRWXU;
  if (!check_flag(parent_node, flags)) {
    return EACCES;
  }

  mixfs_dinode_t *parent_dnode = MIXFS_GET_DINODE_PTR(parent_node);
  mixfs_ino parent_dnode_ino = MIXFS_GET_DINO_FROM_PTR(parent_dnode);
  mixfs_ino node_ino = MIXFS_GET_DINO_FROM_PTR(node);
  uint32_t entry_offset;

  find_entry(parent_dnode, loc->node_access_2, &entry_offset);
  // TODO(): 对传入的名字处理是否有越界风险？
  mixfs_ulink(parent_dnode_ino, node_ino, entry_offset,
              mixfs_unlink_dir_allowed);
}

int MixfsFchmod(const rtems_filesystem_location_info_t *loc, mode_t mode) {
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;

  return mixfs_fchomd(node, mode);
}

int MixfsChown(const rtems_filesystem_location_info_t *loc, uid_t owner,
               gid_t group) {
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;

  return mixfs_chown((void *)node, owner, group);
}

int MixfsCloneNode(rtems_filesystem_location_info_t *loc) {
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;
  // TODO(): 引用计数增加，VFS
  // 已经在外部克隆了一份rtems_filesystem_location_info_t int ret =
  // node_clone(node); if (ret != 0) return -EINVAL;

  return increase_reference(node);
}

void MixfsFreeNode(const rtems_filesystem_location_info_t *loc) {
  MixFsInfo *fs_info = (MixFsInfo *)loc->mt_entry->fs_info;
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;
  void *root_node = (void *)((uintptr_t)fs_info->super_block +
                             fs_info->super_block->root_inode_offset);

  if (node == root_node) {
    mixfs_inode_head_t *head = (mixfs_inode_head_t *)node;
    if (head->reference_count == 1) {
      printf(
          "[MixFS FreeNode] Protected root node from final release by "
          "eval_path.\n");
      return;
    }
  }

  release_reference((void *)node);
}

int MixfsMount(rtems_filesystem_mount_table_entry_t *mt_entry) {
  mixfs_inode_head_t *node =
      (mixfs_inode_head_t *)mt_entry->mt_point_node->location.node_access;

  int ret;
  if (is_dir(node)) {
    mixfs_dinode_t *dir = MIXFS_GET_DINODE_PTR(node);
    // TODO(): 目录 node 应该有一个标识是否为挂载点
    // ret = set_mount_entry(node, mt_entry);
  } else {
    ret = -ENOTDIR;
  }
  return ret;
}

int MixfsUnmount(rtems_filesystem_mount_table_entry_t *mt_entry) {
  mixfs_dinode_t *node =
      (mixfs_dinode_t *)mt_entry->mt_point_node->location.node_access;

  int ret;
  if (is_dir(node)) {
    mixfs_dinode_t *dir = MIXFS_GET_DINODE_PTR(node);
    // TODO(): 目录 node 应该有一个挂载点字段
    // ret = set_mount_entry(node, NULL);
  } else {
    ret = -ENOTDIR;
  }
  return ret;
}

// TODO(): 通过 Dram 上的信息更新 NVM 后清理 Dram
void MixFsunmountMe(rtems_filesystem_mount_table_entry_t *temp_mt_entry) {
  MixFsInfo *mix_fs_inofo = temp_mt_entry->fs_info;
  MixfsLock(mix_fs_inofo);  // TODO(): VFS 是否已经上锁？

  // TODO(): 更新 NVM 上的 SIT
  // update_sit_by_free_block_manager(mix_fs_inofo->ssd_block_manager,
  // mix_fs_inofo->super_block->sit_offset);

  // TODO(): 更新 NVM 上的 SSA
  // update_ssa_by_dram_ssa(mix_fs_inofo->ssa_manager,
  // mix_fs_inofo->super_block->ssa_offset);

  // TODO(): 设置安全卸载(正常刷回 NVM )标志(通过accessor)
  // safe_flush()

  // TODO(): 销毁内存上的管理器
  DestorySsdAccessor(mix_fs_inofo->ssd_accessor);
  nvm_allocator_destroy();
  DestroySsdFreeBlockManager(mix_fs_inofo->ssd_free_block_manager);
  DestoryNodeManager(mix_fs_inofo->inode_manager);
  // FreeSsaManager(mix_fs_inofo->ssa_manager);
  // FreeNvmAccessor(mix_fs_inofo->nvm_accessor);
  MixfsUnlock(mix_fs_inofo);
  rtems_recursive_mutex_destroy(&mix_fs_inofo->lock);
  // FreeMixFsInfo(mix_fs_inofo);
  temp_mt_entry->fs_info = NULL;
}

int MixfsUtimens(const rtems_filesystem_location_info_t *loc,
                 struct timespec times[2]) {
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;
  // int ret = Utime(node, *times);
  // return ret;
}

// TODO(): 符号链接(软链接，注意跟硬链接的区别)
// ! mknod 的特异版本，比 mknod 多一个写入链接内容到文件数据
int MixfsSymlink(const rtems_filesystem_location_info_t *parentloc,
                 const char *name, size_t namelen, const char *target) {
  mixfs_inode_head_t *parent_node =
      (mixfs_inode_head_t *)parentloc->node_access;

  // TODO(): 是否需要 node 提供一个特定的接口，或者在这里实现？
}

// TODO(): 读取符号
ssize_t MixfsReadlink(const rtems_filesystem_location_info_t *loc, char *buf,
                      size_t bufsize) {
  mixfs_inode_head_t *node = (mixfs_inode_head_t *)loc->node_access;

  // TODO(): 是否需要 node 提供一个特定的接口，或者在这里实现？
}

// TODO(): 返回值的标准
int MixfsRename(const rtems_filesystem_location_info_t *oldparentloc,
                const rtems_filesystem_location_info_t *oldloc,
                const rtems_filesystem_location_info_t *newparentloc,
                const char *name, size_t namelen) {
  mixfs_inode_head_t *oldparent_node =
      (mixfs_inode_head_t *)oldparentloc->node_access;
  mixfs_inode_head_t *newparent_node =
      (mixfs_inode_head_t *)newparentloc->node_access;
  mixfs_inode_head_t *old_node = (mixfs_inode_head_t *)oldloc->node_access;

  mixfs_ino old_parent_ino = MIXFS_GET_INO_FROM_HEAD_PTR(oldparent_node);
  mixfs_ino new_parent_ino = MIXFS_GET_INO_FROM_HEAD_PTR(newparent_node);
  mixfs_ino old_node_ino = MIXFS_GET_INO_FROM_HEAD_PTR(old_node);

  mixfs_dinode_t *oldparent_dnode = MIXFS_GET_DINODE_PTR(old_parent_ino);

  if (mixfs_link(new_parent_ino, old_node_ino, name, namelen, false)) {
    return -EFAULT;
  };

  uint32_t entry_offset;
  // TODO(): 对传入的名字处理是否有越界风险？
  find_entry(oldparent_dnode, oldloc->node_access_2, &entry_offset);
  if (mixfs_ulink(old_parent_ino, old_node_ino, entry_offset,
                  mixfs_unlink_dir_allowed)) {
    return -EFAULT;
  };

  return 0;
}

int MixfsStatvfs(const rtems_filesystem_location_info_t *loc,
                 struct statvfs *buf) {
  MixFsInfo *mix_fs_info = loc->mt_entry->fs_info;
  printf("[ MixfsStatvfs ] MixfsStatvfs called!\n");
  // TODO(): 填充 statvfs 的内容
  return 0;
}

// ****************************** Public API ******************************

// 定义ops表
const rtems_filesystem_operations_table kMixfsOps = {
    .lock_h = MixfsInstanceLock,
    .unlock_h = MixfsInstanceUnlock,
    .eval_path_h = MixfsEvalPath,
    .are_nodes_equal_h = rtems_filesystem_default_are_nodes_equal,
    .mknod_h = MixFsMknod,
    .rmnod_h = MixfsRmnod,
    .fchmod_h = MixfsFchmod,
    .chown_h = MixfsChown,
    .clonenod_h = MixfsCloneNode,
    .freenod_h = MixfsFreeNode,
    .mount_h = MixfsMount,
    .unmount_h = MixfsUnmount,
    .fsunmount_me_h = MixFsunmountMe,
    .utimens_h = MixfsUtimens,
    .symlink_h = MixfsSymlink,
    .readlink_h = MixfsReadlink,
    .rename_h = MixfsRename,
    .statvfs_h = MixfsStatvfs};