#include "minifs.h"

// 这是我们提供给VFS的“构造函数”
int minifs_mount(rtems_filesystem_mount_table_entry_t* mt_entry, const void* data)
{
    printf("Mounting minifs file system...\n");
    
    minifs_fs_info_t* fs_info = &minifs_instance;
    memset(fs_info, 0, sizeof(*fs_info));

    // 1. 初始化根目录节点：初始化根目录的页表项（链表）
    IMFS_directory_t *root_dir = &fs_info->root_dir;
    IMFS_node_preinitialize(
        &root_dir->Node,
        &IMFS_mknod_control_dir_default.node_control, // 使用IMFS为目录提供的默认control
        "/", // 根目录的名字可以是简单的/
        1,
        S_IFDIR | 0755 // 明确告诉它这是一个目录，并设置权限
    );
    IMFS_node_initialize_directory(&fs_info->root_dir.Node, NULL);

    // 2. 建立文件节点 "hello.txt"
    IMFS_linearfile_t *hello_file = &fs_info->hello_file;
    IMFS_node_preinitialize(
        &hello_file->File.Node,
        &IMFS_node_control_linfile, // 使用 IMFS 公开的线性文件 control
        "hello.txt",
        strlen("hello.txt"),
        S_IFREG | 0444 // 文件类型和权限
    );
    hello_file->direct = (void*) hello_content;
    hello_file->File.size = strlen(hello_content); // 设置文件大小

    // 3. 将文件节点添加到根目录 (使用公开的 inline 函数)
    IMFS_add_to_directory(&fs_info->root_dir.Node, &hello_file->File.Node);

    // 4. 挂接操作函数表 (核心步骤)
    mt_entry->ops = &minifs_ops;
    mt_entry->fs_info = fs_info;

    // 5. 设置并初始化文件系统根节点 (mt_fs_root)
    rtems_filesystem_location_info_t* rootloc = &mt_entry->mt_fs_root->location;
    rootloc->handlers = &minifs_file_handlers; // 根目录使用minifs的文件handlers
    rootloc->node_access = &fs_info->root_dir.Node;

    printf("minifs file system mounted successfully.\n");
    return 0; // 成功
}