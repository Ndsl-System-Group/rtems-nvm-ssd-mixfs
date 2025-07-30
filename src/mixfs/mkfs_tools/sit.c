#include "sit.h"

#include <errno.h>
#include <malloc.h>
#include <stddef.h>

#include "nvm_allocator.h"

static Sit *g_sit = NULL;

// ****************************** Public API ******************************

int InitSit(Sit *this, uint32_t total_ssd_blocks) {
  if (total_ssd_blocks == 0) {
    return -EINVAL;
  }

  if (g_sit == NULL) {
    g_sit = NvmAlloc(sizeof(Sit));
    if (g_sit == NULL) {
      return -ENOMEM;
    }
    g_sit->sit_array_ptr = NvmAlloc(total_ssd_blocks * sizeof(SitEntry));
    if (g_sit->sit_array_ptr == NULL) {
      return -ENOMEM;
    }
    g_sit->size = total_ssd_blocks;
  }

  this = g_sit;

  return 0;
}

// ****************************** Private API ******************************

inline int SitEntrySet(SitEntry *this) {
  if (this == NULL || !this->valid) {
    return -EINVAL;
  }
  return 0;
};

inline int SitEntryGet(SitEntry *this) {
  if (this == NULL || !this->valid) {
    return -EINVAL;
  }
  return 0;
}

inline bool SitEntryIsValid(SitEntry *this) {
  if (this == NULL) {
    return -EINVAL;
  }
  return this->valid;
}

inline int SitEntryValidate(SitEntry *this) {
  if (this == NULL) {
    return -EINVAL;
  }
  this->valid = true;
  return 0;
}

inline int SitEntryInvalidate(SitEntry *this) {
  if (this == NULL) {
    return -EINVAL;
  }
  this->valid = false;
  return 0;
}