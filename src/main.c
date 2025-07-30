/*
 * Hello world example
 */
#include <rtems.h>
#include <stdio.h>
#include <stdlib.h>

#include "mixfs/fs_init_test.h"

rtems_task Init(rtems_task_argument ignored) {
  printf("\nHello World\n");
  FsInitTest();
  exit(0);
}