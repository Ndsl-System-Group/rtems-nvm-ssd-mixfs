/*
 * Hello world example
 */
#include <rtems.h>
#include <stdio.h>
#include <stdlib.h>

#include "mixfs/fs_initializer.h"

rtems_task Init(rtems_task_argument ignored) {
  printf("\nHello World\n");
  FsInitTest();
  exit(0);
}