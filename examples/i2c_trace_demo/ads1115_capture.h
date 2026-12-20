#ifndef EDEV_EXAMPLE_ADS1115_CAPTURE_H
#define EDEV_EXAMPLE_ADS1115_CAPTURE_H

#include "edev/bus/bus_i2c.h"

/* Run one sample and write its result and EI21 frame to stdout. */
void ads1115_trace_capture(edev_i2c_bus_t *hardware_bus);

#endif
