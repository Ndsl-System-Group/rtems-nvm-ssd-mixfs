#include "check_point.h"

static CheckPoint *g_check_point = NULL;

// ****************************** Public API ******************************

int InitCheckPoint(CheckPoint *this) {
  if (!g_check_point || !g_check_point->valid) {
    g_check_point = NvmAlloc(sizeof(CheckPoint));
    if (g_check_point == NULL) {
      fprintf(stderr, "Failed to allocate memory for CheckPoint.\n");
      return -ENOMEM;
    }
    g_check_point->check_point_size = sizeof(CheckPoint);
    g_check_point->valid = true;
    printf("CheckPoint initialized successfully.\n");
  }

  this = g_check_point;

  return 0;
};
