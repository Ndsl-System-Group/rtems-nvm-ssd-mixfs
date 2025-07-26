// ===================================
// minifs.h - 主头文件
// ===================================
#ifndef MINIFS_H
#define MINIFS_H
#include <rtems.h>
#include <rtems/libio.h>
#include <rtems/fs.h>      // <-- 修正: 确保这个头文件存在，它提供了路径解析API
#include <rtems/imfsimpl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>

// 1. 全局数据和类型的声明 (使用 extern)
//    实际的定义将放在 .c 文件中

// 定义我们的文件系统实例结构
typedef struct {
    IMFS_directory_t  root_dir;
    IMFS_linearfile_t hello_file;
} minifs_fs_info_t;

// 声明全局实例变量
extern minifs_fs_info_t minifs_instance;
// 声明文件内容变量
extern const char hello_content[];

// 2. 所有操作表的外部声明

// 声明我们自定义的 file handlers 表
extern const rtems_filesystem_file_handlers_r minifs_file_handlers;
// 声明我们自定义的 operations 表
extern const rtems_filesystem_operations_table minifs_ops;


// 3. 所有我们自己实现的函数的原型

// mount 函数原型
int minifs_mount(rtems_filesystem_mount_table_entry_t *mt_entry, const void *data);

// 初始化/测试函数原型
void test_minifs(void);

#endif // MINIFS_H