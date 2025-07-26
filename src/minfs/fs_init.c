#include "minifs.h"
#include <errno.h> // <-- 提供了 errno

// 注册文件系统类型的“名片”
static const rtems_filesystem_table_t minifs_fs_table = {
    .type = "minifs", // 文件系统类型名
    .mount_h = minifs_mount // 挂载函数入口
};

// 整个Demo的入口函数
void test_minifs(void) {
    int rv;

    // 1. "提交蓝图": 向VFS注册 "minifs" 文件系统类型
    rv = rtems_filesystem_register("minifs", minifs_mount);
    if (rv != 0) {
        printf("Failed to register minifs: %s\n", strerror(errno));
        return;
    }
    printf("Successfully registered file system type 'minifs'.\n");

    // 2. 创建挂载点的父目录 /mnt
    printf("INFO: Attempting to create directory /mnt...\n");
    rv = mkdir("/mnt", 0755);
    // 这里我们不严格检查错误，因为 /mnt 可能已经存在。
    // 一个更健壮的方法是检查 errno 是否为 EEXIST。
    if (rv != 0 && errno != EEXIST) {
        printf("ERROR: Failed to create directory /mnt: %s\n", strerror(errno));
        return;
    }
    printf("OK: Directory /mnt exists or was created.\n");

    // 3. 创建挂载点 /mnt/mfs
    printf("INFO: Attempting to create mount point /mnt/mfs...\n");
    rv = mkdir("/mnt/mfs", 0755);
    if (rv != 0 && errno != EEXIST) {
        printf("ERROR: Failed to create mount point /mnt/mfs: %s\n", strerror(errno));
        return;
    }
    printf("OK: Mount point /mnt/mfs exists or was created.\n");


    // 3. "建筑落成并网": 挂载minifs实例到/mnt/mfs
    rv = mount(
        NULL,                  // source: 对于内存文件系统，源是NULL
        "/mnt/mfs",            // target: 挂载点
        "minifs",              // filesystemtype: 我们注册的类型
        RTEMS_FILESYSTEM_READ_WRITE, // options
        NULL                   // data: 传给mount_h的额外数据
    );
    if (rv != 0) {
        printf("Failed to mount minifs at /mnt/mfs: %s\n", strerror(errno));
        return;
    }
    printf("Successfully mounted 'minifs' on /mnt/mfs.\n");

    // 4. 验证交互
    printf("Attempting to read /mnt/mfs/hello.txt ...\n");
    int fd = open("/mnt/mfs/hello.txt", O_RDONLY);
    if (fd != -1) {
        char buffer[128];
        ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0';
            printf("Read from file: \"%s\"\n", buffer);
        }
        close(fd);
    } else {
        printf("Failed to open /mnt/mfs/hello.txt: %s\n", strerror(errno));
    }
}