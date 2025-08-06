// src/nvm_malloc.c

#include "nvm_malloc.h"
#include <stdio.h>
#include <stdlib.h>

void* nvm_malloc(size_t size) {
    printf("--> nvm_malloc: Requesting %zu bytes\n", size);

    void* ptr = malloc(size);

    if (ptr != NULL) {
        printf("<-- nvm_malloc: Allocated at %p\n", ptr);
    } else {
        printf("<-- nvm_malloc: Allocation FAILED\n");
    }

    return ptr;
}

void nvm_free(void* ptr) {
    if (ptr == NULL) {
        return;
    }

    printf("--> nvm_free: Freeing memory at %p\n", ptr);

    free(ptr);
    
    printf("<-- nvm_free: Memory freed\n");
}