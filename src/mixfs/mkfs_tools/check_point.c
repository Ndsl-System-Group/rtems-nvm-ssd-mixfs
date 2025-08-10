#include "check_point.h"

#include "const_def.h"
#include "nvm_allocator/nvm_allocator.h"

// ****************************** Public API ******************************

CheckPoint* InitCheckPoint(NvmAllocator* nvm_allcoator) {
  CheckPoint* check_point = NvmAlloc(nvm_allcoator, kNvmBlockSize);
  if (check_point == NULL) {
    fprintf(stderr, "Failed to allocate memory for CheckPoint.\n");
    return NULL;
  }

  check_point->check_point_size = kNvmBlockSize;
  check_point->valid = true;
  printf("CheckPoint initialized successfully.\n");

  return check_point;
}
