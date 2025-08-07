#include "node_id_manager.h"

#include <malloc.h>

#include "nvm_malloc.h"

static const uint32_t kFileNodeSize = 1024;
static const uint32_t kDirNodeSize = 4096;

NodeIDManager* InitNodeIDManager(void) {
  NodeIDManager* node_id_manager = calloc(1, sizeof(NodeIDManager));
  if (node_id_manager == NULL) {
    return NULL;
  }

  node_id_manager->valid = true;
  return node_id_manager;
};

void DestoryNodeIDManager(NodeIDManager* this) {
  if (this == NULL || this->valid == false) {
    return;
  }
  free(this);
};

uintptr_t AllocDirNodeID(void) {
  void* nvm_ptr = nvm_malloc(kDirNodeSize);
  return (uintptr_t)nvm_ptr;
};

uintptr_t AllocFileNodeID(void) {
  void* nvm_ptr = nvm_malloc(kFileNodeSize);
  return (uintptr_t)nvm_ptr;
};
