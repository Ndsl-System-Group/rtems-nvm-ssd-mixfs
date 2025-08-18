#include "nvm_accessor.h" // 首先包含自己的头文件

#include <sys/mman.h>
#include <unistd.h>
// 编译时可能需要 NULL 的定义
#include <stddef.h> 

#define NVM_ACCESSOR_MEMORY_SIZE (64 * 1024 * 1024)

// --- 内部定义 ---

// 结构体的完整定义只在这里
struct NvmAccessor {
    size_t size;
    int version;
};

// 全局变量的定义也只在这里
static NvmAccessor* g_instance = NULL;


// --- 函数体 (定义) ---

NvmAccessor* nvm_accessor_create(void) {
    if (g_instance != NULL) {
        return g_instance;
    }

    void* memory_block = mmap(
        NULL,
        NVM_ACCESSOR_MEMORY_SIZE,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANON,
        -1,
        0
    );

    if (memory_block == MAP_FAILED) {
        return NULL;
    }

    g_instance = (NvmAccessor*)memory_block;
    g_instance->version = 1;
    g_instance->size = NVM_ACCESSOR_MEMORY_SIZE;

    return g_instance;
}

void nvm_accessor_destroy(void) {
    if (g_instance == NULL) {
        return;
    }
    
    // 注意：munmap 的返回值应该被检查，但在精简版中省略
    munmap(g_instance, NVM_ACCESSOR_MEMORY_SIZE);
    
    g_instance = NULL;
}

int nvm_accessor_get_version(NvmAccessor* accessor) {
    if (accessor == NULL || accessor != g_instance) {
        return -1; 
    }
    return accessor->version;
}

size_t nvm_accessor_get_size(NvmAccessor* accessor) {
    if (accessor == NULL || accessor != g_instance) {
        return 0;
    }
    return accessor->size;
}