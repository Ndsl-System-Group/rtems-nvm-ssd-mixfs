/*
 * Hello world example
 */
#include <rtems.h>
#include <stdlib.h>
#include <stdio.h>
#include "minfs/minifs.h"

rtems_task Init(
  rtems_task_argument ignored
)
{
  printf( "\nHello World\n" );
  test_minifs();
  exit( 0 );
}