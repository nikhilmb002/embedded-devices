#ifndef EDEV_EXAMPLE_ADS1115_SAMPLE_H
#define EDEV_EXAMPLE_ADS1115_SAMPLE_H

#include "edev/bus/bus_i2c.h"

enum {
    ADS1115_TRACE_POLL_MS = 100,
    /* Initialization and result each use two transfers. Trigger uses one. */
    ADS1115_TRACE_ENTRIES = 5 + 2 * ADS1115_TRACE_POLL_MS,
    /* Each 16-bit register operation adds one pointer byte and two data bytes. */
    ADS1115_TRACE_PAYLOAD = 9 + 3 * ADS1115_TRACE_POLL_MS,
    ADS1115_TRACE_FILE_CAPACITY = 4096,
};

int ads1115_trace_sample(edev_i2c_bus_t *bus, int16_t *counts);
int ads1115_generated_sample(edev_i2c_bus_t *bus, int16_t *counts);

#endif
