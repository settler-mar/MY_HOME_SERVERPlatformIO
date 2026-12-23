#ifndef HKL_EA8_MASTER_H
#define HKL_EA8_MASTER_H

#ifndef CONFIG_FILE
#define CONFIG_FILE "hkl_ea8_master"
#endif
#include "hkl_ea8_slave.h"

#define BOILER_CTRL
#define BOILER_CTRL_SMALL_DEMAND_LOAD 1.0f
#define BOILER_CTRL_SMALL_DEMAND_DELAY_S 180

// Dedicated OpenTherm transport on the exposed HMI/1-Wire header.
#define OPENTHERM
#define ENABLE_OT_STATS
#define OPENTHERM_IN_PIN 15
#define OPENTHERM_OUT_PIN 16
#define OPENTHERM_POLL_IDS 3, 5, 6, 15, 17, 25, 26, 33, 35, 48, 49, 56, 57, 115, 125

#endif
