#ifndef NVM_ACCESSOR_H
#define NVM_ACCESSOR_H

#include <stddef.h>

typedef struct NvmAccessor NvmAccessor;

NvmAccessor* nvm_accessor_create(void);

void nvm_accessor_destroy(void);

void* nvm_accessor_get_address(void);

size_t nvm_accessor_get_size(void);

#endif // NVM_ACCESSOR_H