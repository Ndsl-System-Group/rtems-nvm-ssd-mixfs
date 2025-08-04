#include <rtems.h>
#include <stdio.h>
#include "nvm_malloc.h"

#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER

#define CONFIGURE_MAXIMUM_TASKS 1

#define CONFIGURE_UNIFIED_WORK_SPACE_SIZE (64 * 1024)

#define CONFIGURE_RTEMS_INIT_TASKS_TABLE

#define CONFIGURE_INIT

#include <rtems/confdefs.h>

rtems_task Init(rtems_task_argument ignored)
{
    printf("\n*** Begin of Malloc Wrapper Test ***\n");

    void* my_memory = nvm_malloc(128);

    if (my_memory != NULL) {
        printf("Test SUCCESS: Memory allocated via wrapper.\n");
        nvm_free(my_memory);
        printf("Test SUCCESS: Memory freed via wrapper.\n");
    } else {
        printf("Test FAILURE: Memory allocation via wrapper failed.\n");
    }

    printf("*** End of Malloc Wrapper Test ***\n");

    rtems_shutdown_executive(0);
}