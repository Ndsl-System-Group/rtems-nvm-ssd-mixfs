#include "nvm_accessor.h"

#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define NVM_ACCESSOR_MEMORY_SIZE (64 * 1024 * 1024)

struct NvmAccessor {
    void* nvm_address;
    size_t size;
};

static NvmAccessor g_instance;
static int g_is_initialized = 0;

int nvm_accessor_create(void) {
    if (g_is_initialized) {
        return 0;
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
        perror("mmap failed in nvm_accessor_init");
        return -1;
    }

    g_instance.nvm_address = memory_block;
    g_instance.size = NVM_ACCESSOR_MEMORY_SIZE;
    g_is_initialized = 1;

    return 0;
}

void nvm_accessor_destroy(void) {
    if (!g_is_initialized) {
        return;
    }
    
    munmap(g_instance.nvm_address, g_instance.size);
    
    g_instance.nvm_address = NULL;
    g_instance.size = 0;
    g_is_initialized = 0;
}

void* nvm_accessor_get_address(void) {
    if (!g_is_initialized) {
        fprintf(stderr, "Warning: NVM accessor is not initialized.\n");
        return NULL;
    }
    return g_instance.nvm_address;
}

size_t nvm_accessor_get_size(void) {
    if (!g_is_initialized) {
        fprintf(stderr, "Warning: NVM accessor is not initialized.\n");
        return 0;
    }
    return g_instance.size;
}