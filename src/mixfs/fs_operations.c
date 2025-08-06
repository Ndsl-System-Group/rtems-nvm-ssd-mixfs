#include "fs_operations.h"

#include <stdbool.h>

#include "node/inode.h"
#include "mixfs.h"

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
  IMFS_jnode_t *node = (IMFS_jnode_t *)currentloc->node_access;

  // TODO(): 检查是否是目录节点
  return S_ISDIR(node->st_mode);
}

static rtems_filesystem_eval_path_generic_status MixfsEvalToken(
    rtems_filesystem_eval_path_context_t *ctx, void *arg, const char *token,
    size_t tokenlen) {
  rtems_filesystem_location_info_t *currentloc =
      rtems_filesystem_eval_path_get_currentloc(ctx);
  MixFsInfo *mixfs_info = (MixFsInfo *)currentloc->mt_entry->fs_info;
  IMFS_jnode_t *node = (IMFS_jnode_t *)currentloc->node_access;

  int eval_flags = rtems_filesystem_eval_path_get_flags(ctx);
  bool access_ok = rtems_filesystem_eval_path_check_access(
      ctx, eval_flags, node->st_mode, node->st_uid, node->st_gid);
  if (!access_ok) {
    return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;
  }

  // TODO(): 调用目录文件寻找目录项的接口
  // bool find_ok FindEntryInDirNode(dir_node, entry_node, token);
  // if(!find_ok) return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_NO_ENTRY;

  // TODO(): 符号链接处理
  // bool is_link = IsLink(entry_node);
  // rtems_filesystem_eval_path_recursive(ctx, target_path,
  // strlen(target_path));

  // TODO(): 挂载点处理
  // bool is_mount = IsMount(entry_node)
  // rtems_filesystem_eval_path_restart(ctx, &fs2_root_loc);

  bool is_end = rtems_filesystem_eval_path_has_path(ctx);

  if (is_end) {
    return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_DONE;
  }
  // TODO()：检查下一级是不是目录
  // bool is_dir = IsMount(entry_node);
  // if(is_dir)
  //   return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_CONTINUE;
  // else {
  //   rtems_filesystem_eval_path_error(ctx, ENOTDIR);
  //   return RTEMS_FILESYSTEM_EVAL_PATH_GENERIC_DONE;
  // }
}

static const rtems_filesystem_eval_path_generic_config kMixfsEvalConfig = {
    .is_directory = MixfsIsDirectory, .eval_token = MixfsEvalToken};

static void MixfsEvalPath(rtems_filesystem_eval_path_context_t *ctx) {
  rtems_filesystem_eval_path_generic(ctx, NULL, &kMixfsEvalConfig);
}

// TODO(!): 节点操作的顺序？
int MixFsMknod(const rtems_filesystem_location_info_t *parentloc,
               const char *name, size_t namelen, mode_t mode, dev_t dev) {
  IMFS_jnode_t *parent_node = (IMFS_jnode_t *)parentloc->node_access;
  // TODO(): 检查父目录权限
  // int flags = READ | WRITE
  // bool access_ok = check_flag(parent_node, flags)
  // if(access_ok == false)
  // goto fail_check_flags

  // TODO(): 通过 node 管理器找到一个空闲 node
  // IMFS_jnode_t *node = alloc_node(node_manager);
  // if(node == NULL)
  // goto fail_alloc_node

  // TODO(): node 初始化
  // int ret = init_node(node_manager, node, name, mode);
  // goto fail_init_node

  // TODO(): 在父节点上添加一个条目
  // ret = add_entry(parent_node, node, name, namelen);
  // goto fail_add_entry:

  return 0;

  // fail_add_entry
  //    return ret;
  // fail_init_node:
  //   free_node(node_manager, node);
  //   return -EINVAL;
  // fail_alloc_node:
  //   return -ENOMEM;
  // fail_check_flags:
  //   return -EACCES;
}

int MixfsRmnod(const rtems_filesystem_location_info_t *parentloc,
               const rtems_filesystem_location_info_t *loc) {
  IMFS_jnode_t *parent_node = (IMFS_jnode_t *)parentloc->node_access;
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;
  // TODO(): 检查父目录权限
  // int flags = READ | WRITE
  // bool access_ok = check_flag(parent_node, flags)
  // if(access_ok == false)
  // goto fail_check_flags

  // TODO(): 在空闲 node 链表上添加
  // int ret = free_node(node_manager, node);
  // if(ret != 0)
  // goto fail_free_node;

  // TODO(): 减少 node 一个 nlink ，count_reference 是 0 的话再彻底销毁
  // ret = release_nlink(node);
  // if(ret != 0)
  // goto fail_release_nlink;

  // TODO(): 父节点删除这个条目
  // ret = del_entry(parent_node, entry_off);
  // goto fail_add_entry:
}

int MixfsFchmod(const rtems_filesystem_location_info_t *loc, mode_t mode) {
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;

  // TODO(): 节点的权限修改
  // int ret = fchomd(node);
  // return ret;
}

int MixfsChown(const rtems_filesystem_location_info_t *loc, uid_t owner,
               gid_t group) {
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;

  // TODO(): 节点的所有权修改
  // int ret = chown(node, owner, group);
  // return ret;
}

int MixfsCloneNode(rtems_filesystem_location_info_t *loc) {
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;
  // TODO(): 引用计数增加，VFS
  // 已经在外部克隆了一份rtems_filesystem_location_info_t int ret =
  // node_clone(node); if (ret != 0) return -EINVAL;

  return 0;
}

void MixfsFreeNode(const rtems_filesystem_location_info_t *loc) {
  IMFS_jnode_t *node = loc->node_access;

  // TODO(): 减少 node 的一个引用
  // ret = release_reference(node);
  // if(ret != 0)
  // goto fail_release_reference;
}

int MixfsMount(rtems_filesystem_mount_table_entry_t *mt_entry) {
  IMFS_jnode_t *node = mt_entry->mt_point_node->location.node_access;

  int ret;
  // TODO(): 检查挂载点是否是目录
  if (is_dir(node)) {
    IMFS_directory_t *dir = (IMFS_directory_t *)node;
    // TODO(): 目录 node 应该有一个标识是否为挂载点
    ret = set_mount_entry(node, mt_entry);
  } else {
    ret = -ENOTDIR;
  }
  return ret;
}

int MixfsUnmount(rtems_filesystem_mount_table_entry_t *mt_entry) {
  IMFS_jnode_t *node = mt_entry->mt_point_node->location.node_access;

  int ret;
  // TODO(): 检查挂载点是否是目录
  if (is_dir(node)) {
    IMFS_directory_t *dir = (IMFS_directory_t *)node;
    // TODO(): 目录 node 应该有一个挂载点字段
    ret = set_mount_entry(node, NULL);
  } else {
    ret = -ENOTDIR;
  }
  return ret;
}

// TODO(): 通过 Dram 上的信息更新 NVM 后清理 Dram
void MixFsunmountMe(rtems_filesystem_mount_table_entry_t *temp_mt_entry) {
  MixFsInfo *mix_fs_inofo = temp_mt_entry->fs_info;
  // TODO(): 如何查看可以安全卸载？
  MixfsUnlock(mix_fs_inofo);

  // TODO(): 更新 NVM 上的 SIT
  // update_sit_by_free_block_manager(mix_fs_inofo->ssd_block_manager,
  // mix_fs_inofo->super_block->sit_offset);

  // TODO(): 更新 NVM 上的 SSA
  // update_ssa_by_dram_ssa(mix_fs_inofo->ssa_manager,
  // mix_fs_inofo->super_block->ssa_offset);

  // TODO(): 设置安全卸载(正常刷回 NVM )标志(通过accessor)
  // safe_flush()

  // TODO(): 销毁内存上的管理器
  // FreeSsdBlockManager(mix_fs_inofo->ssd_block_manager);
  // FreeNodeManager(mix_fs_inofo->inode_manager);
  // FreeSsaManager(mix_fs_inofo->ssa_manager);
  // TODO(): 关闭设备句柄(即模拟NVM的访问器、分配器)
  // FreeNvmAllocator(mix_fs_inofo->nvm_allocator);
  // FreeNvmAccessor(mix_fs_inofo->nvm_accessor);
  MixfsUnlock(mix_fs_inofo);
  rtems_recursive_mutex_destroy(&mix_fs_inofo->lock);
  // FreeMixFsInfo(mix_fs_inofo);
  temp_mt_entry->fs_info = NULL;
}

int MixfsUtimens(const rtems_filesystem_location_info_t *loc,
                 struct timespec times[2]) {
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;
  // int ret = Utime(node, *times);
  // return ret;
}

// TODO(): 符号链接(软链接，注意跟硬链接的区别)
// ! mknod 的特异版本，比 mknod 多一个写入链接内容到文件数据
int MixfsSymlink(const rtems_filesystem_location_info_t *parentloc,
                 const char *name, size_t namelen, const char *target) {
  IMFS_jnode_t *parent_node = (IMFS_jnode_t *)parentloc->node_access;

  // TODO(): 是否需要 node 提供一个特定的接口，或者在这里实现？
}

// TODO(): 读取符号
ssize_t MixfsReadlink(const rtems_filesystem_location_info_t *loc, char *buf,
                      size_t bufsize) {
  IMFS_jnode_t *node = (IMFS_jnode_t *)loc->node_access;

  // TODO(): 是否需要 node 提供一个特定的接口，或者在这里实现？
}

int MixfsRename(const rtems_filesystem_location_info_t *oldparentloc,
                const rtems_filesystem_location_info_t *oldloc,
                const rtems_filesystem_location_info_t *newparentloc,
                const char *name, size_t namelen) {
  IMFS_jnode_t *oldparent_node = (IMFS_jnode_t *)oldparentloc->node_access;
  IMFS_jnode_t *newparent_node = (IMFS_jnode_t *)newparentloc->node_access;
  IMFS_jnode_t *old_node = (IMFS_jnode_t *)oldloc->node_access;

  // TODO(): 从旧目录删除节点
  // ret = del_entry(oldparent_node, entry_off);

  // TODO(): 旧节点变成新节点
  // IMFS_jnode_t *new_node = rename(old_node, name, namelen);

  // TODO(): 添加新节点到新目录
  // ret = add_entry(newparent_node, new_node, name, namelen);

  // return ret;
}

int MixfsStatvfs(const rtems_filesystem_location_info_t *loc,
                 struct statvfs *buf) {
  MixFsInfo *mix_fs_info = loc->mt_entry->fs_info;

  // TODO(): 填充 statvfs 的内容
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