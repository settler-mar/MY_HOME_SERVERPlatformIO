#ifndef HKL_EA8_SLAVE_H
#define HKL_EA8_SLAVE_H

#ifndef CONFIG_FILE
#define CONFIG_FILE "hkl_ea8_slave"
#endif
#define LOOP_CORE0_STACK_BYTES (18 * 1024)
#define LOOP_CORE1_STACK_BYTES (14 * 1024)
#define HEAP_FAILURE_DIAGNOSTICS
#define WEB_VALUES_STATIC_BUFFER
#include "hkl_ea8_base.h"

#endif
