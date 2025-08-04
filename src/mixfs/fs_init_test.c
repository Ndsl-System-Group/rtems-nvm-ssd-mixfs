#include <errno.h>
#include <sys/_default_fcntl.h>
#include <stdio.h>

#include "mixfs.h"
#include "mount_me.h"

// 整个Demo的入口函数
void FsInitTest(void) {
  int ret = 0;

  ret = rtems_filesystem_register("mixfs", MinifsMountMe);
  if (ret != 0) {
    printf("Failed to register minifs: %s\n", strerror(errno));
    return;
  }
  printf("Successfully registered file system type 'minifs'.\n");

  // 2. 创建挂载点的父目录 /mnt
  printf("INFO: Attempting to create directory /mnt...\n");
  ret =
      mkdir("/mnt", S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH);
  // 这里我们不严格检查错误，因为 /mnt 可能已经存在。
  // 一个更健壮的方法是检查 errno 是否为 EEXIST。
  if (ret != 0 && errno != EEXIST) {
    printf("ERROR: Failed to create directory /mnt: %s\n", strerror(errno));
    return;
  }
  printf("OK: Directory /mnt exists or was created.\n");

  // 3. 创建挂载点 /mnt/mfs
  printf("INFO: Attempting to create mount point /mnt/mfs...\n");
  ret = mkdir("/mnt/mfs",
              S_IFDIR | S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH);
  if (ret != 0 && errno != EEXIST) {
    printf("ERROR: Failed to create mount point /mnt/mfs: %s\n",
           strerror(errno));
    return;
  }
  printf("OK: Mount point /mnt/mfs exists or was created.\n");

  // 3. "建筑落成并网": 挂载minifs实例到/mnt/mfs
  ret = mount(NULL,        // source: 对于内存文件系统，源是NULL
              "/mnt/mfs",  // target: 挂载点
              "minifs",    // filesystemtype: 我们注册的类型
              RTEMS_FILESYSTEM_READ_WRITE,  // options
              NULL                          // data: 传给mount_h的额外数据
  );
  if (ret != 0) {
    printf("Failed to mount minifs at /mnt/mfs: %s\n", strerror(errno));
    return;
  }
  printf("Successfully mounted 'minifs' on /mnt/mfs.\n");
}