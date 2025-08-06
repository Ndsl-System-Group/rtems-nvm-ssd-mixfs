// src/nvm_malloc.h

#ifndef NVM_MALLOC_H
#define NVM_MALLOC_H

#include <stddef.h> // 为了使用 size_t 类型

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 包裹后的 malloc 函数。
 *
 * @param size 请求分配的字节数。
 * @return 成功时返回指向已分配内存的指针，失败时返回 NULL。
 */
void* nvm_malloc(size_t size);

/**
 * @brief 包裹后的 free 函数。
 *
 * @param ptr 由 nvm_malloc 返回的指针。
 */
void nvm_free(void* ptr);

#ifdef __cplusplus
}
#endif

#endif // NVM_MALLOC_H