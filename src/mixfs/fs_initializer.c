#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "const_def.h"
#include "mixfs_info.h"
#include "mkfs_tools/mkfs_main.h"
#include "mount_me.h"

// ****************************** Private API ******************************

// 原则: 一个测试线束需要一个清晰的断言机制。
// 这个宏检查一个POSIX调用的返回值，并在失败时打印错误信息。
#define ASSERT_OK(call, msg)                                                 \
  do {                                                                       \
    int rv = (call);                                                         \
    if (rv < 0) {                                                            \
      printf("    [失败] %s: %s (返回值=%d)\n", (msg), strerror(errno), rv); \
      return -1;                                                             \
    } else {                                                                 \
      printf("    [ OK ] %s\n", (msg));                                      \
    }                                                                        \
  } while (0)

/**
 * @brief 在给定的挂载点上运行一套基本的文件系统测试。
 * @param mount_point 文件系统被挂载的路径 (例如, "/mnt/mfs")。
 * @return 成功返回 0, 首次失败时返回 -1。
 */
int RunBasicFsTests(const char* mount_point) {
  char test_dir_path[256];
  char test_file_path[256];
  struct stat st;

  snprintf(test_dir_path, sizeof(test_dir_path), "%s/testdir", mount_point);
  snprintf(test_file_path, sizeof(test_file_path), "%s/testdir/hello.txt",
           mount_point);

  printf("\n--- 开始执行基础文件系统测试 ---\n");
  printf("测试目标: %s\n", mount_point);

  // 1. 目录操作
  printf("  [步骤 1: 目录操作]\n");
  ASSERT_OK(mkdir(test_dir_path, 0755), "创建测试目录");
  ASSERT_OK(stat(test_dir_path, &st), "获取测试目录状态");
  if (!S_ISDIR(st.st_mode)) {
    printf("    [失败] 路径 '%s' 在创建后不是一个目录。\n", test_dir_path);
    return -1;
  }

  // 2. 文件创建、写入、关闭
  printf("\n  [步骤 2: 文件创建与写入]\n");
  const char* write_buf = "你好，MixFS! 这是一个测试。";
  int fd = -1;
  ASSERT_OK((fd = open(test_file_path, O_WRONLY | O_CREAT, 0644)),
            "创建并以写模式打开文件");
  ASSERT_OK(write(fd, write_buf, strlen(write_buf)), "向文件写入数据");
  ASSERT_OK(close(fd), "关闭文件");
  fd = -1;

  // 3. 文件读取与校验
  printf("\n  [步骤 3: 文件读取与校验]\n");
  char read_buf[128] = {0};
  ASSERT_OK((fd = open(test_file_path, O_RDONLY)), "重新以读模式打开文件");
  ssize_t bytes_read = -1;
  ASSERT_OK((bytes_read = read(fd, read_buf, sizeof(read_buf) - 1)),
            "从文件读取数据");
  ASSERT_OK(close(fd), "读取后关闭文件");

  if (strncmp(write_buf, read_buf, strlen(write_buf)) != 0) {
    printf("    [失败] 数据校验失败!\n");
    printf("      预期: '%s'\n", write_buf);
    printf("      实际: '%s'\n", read_buf);
    return -1;
  }
  printf("    [ OK ] 数据内容校验成功。\n");

  // 4. 元数据校验
  printf("\n  [步骤 4: 元数据校验]\n");
  ASSERT_OK(stat(test_file_path, &st), "获取文件状态");
  if (st.st_size != strlen(write_buf)) {
    printf("    [失败] 文件大小校验失败!\n");
    printf("      预期: %zu\n", strlen(write_buf));
    printf("      实际: %ld\n", (long)st.st_size);
    return -1;
  }
  printf("    [ OK ] 文件大小校验成功: %ld 字节。\n", (long)st.st_size);

  // 5. 删除操作
  printf("\n  [步骤 5: 删除操作]\n");
  ASSERT_OK(unlink(test_file_path), "删除文件");
  int rv = stat(test_file_path, &st);
  if (rv == 0 || errno != ENOENT) {
    printf("    [失败] 文件在unlink后仍然存在，或stat意外失败。\n");
    return -1;
  }
  printf("    [ OK ] 验证文件在unlink后不存在。\n");
  ASSERT_OK(rmdir(test_dir_path), "移除测试目录");

  printf("--- 所有基础测试通过 ---\n\n");
  return 0;
}

// ****************************** Public API ******************************

// 整个Demo的入口函数
void FsInitTest(void) {
  int ret = 0;

  void* nvm_base_ptr = malloc(kNvmLength);
  if (nvm_base_ptr == NULL) {
    printf("Failed to alloc nvm & ssd. \n");
    return;
  }

  ret = MixFsFormat(nvm_base_ptr, kNvmLength);
  if (ret != 0) {
    printf("Failed to MixFsFormat. \n");
    return;
  }

  ret = rtems_filesystem_register("mixfs", MinifsMountMe);
  if (ret != 0) {
    printf("Failed to register mixfs: %s\n", strerror(errno));
    return;
  }
  printf("Successfully registered file system type 'mixfs'.\n");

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
              "mixfs",     // filesystemtype: 我们注册的类型
              RTEMS_FILESYSTEM_READ_WRITE,  // options
              nvm_base_ptr                  // data: 传给mount_h的额外数据
  );
  if (ret != 0) {
    printf("Failed to mount minifs at /mnt/mfs: %s\n", strerror(errno));
    return;
  }
  printf("Successfully mounted 'minifs' on /mnt/mfs.\n");

  if (RunBasicFsTests("/mnt/mfs") != 0) {
    printf("\n!!!!!!!! 文件系统测试套件失败 !!!!!!!!\n");
    // 在真实系统中，你可能会在此处停机或进入安全模式。
  }
}