#include "check_point.h"

#include "const_def.h"
#include "nvm_allocator/nvm_allocator.h"

static CheckPoint* g_check_point = NULL;

// ****************************** Public API ******************************

CheckPoint* InitCheckPoint(void) {
  if (g_check_point == NULL || g_check_point->valid == false) {
    g_check_point = NvmAlloc(kNvmBlockSize);
    if (g_check_point == NULL) {
      fprintf(stderr, "Failed to allocate memory for CheckPoint.\n");
      return NULL;
    }

    g_check_point->check_point_size = kNvmBlockSize;
    g_check_point->valid = true;
    printf("CheckPoint initialized successfully.\n");
  }

  return g_check_point;
};
