#ifndef NVM_ACCESSOR_H
#define NVM_ACCESSOR_H

#include <stddef.h>

typedef struct NvmAccessor NvmAccessor;

// --- 函数原型 (声明) ---

NvmAccessor* nvm_accessor_create(void);

void nvm_accessor_destroy(void);

int nvm_accessor_get_version(NvmAccessor* accessor);

size_t nvm_accessor_get_size(NvmAccessor* accessor);

#endif // NVM_ACCESSOR_H