/*
 * Hello world example
 */
#include <rtems.h>
#include <stdio.h>
#include <stdlib.h>

#include"file_buffer/file_buffer.h"

rtems_task Init(rtems_task_argument ignored) {
  printf("\nHello World\n");
  
  exit(0);
}