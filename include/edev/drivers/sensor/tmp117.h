#ifndef EDEV_TMP117_H
#define EDEV_TMP117_H

#include "edev/bus/i2c_dev.h"

typedef struct {
    edev_i2c_dev_t dev;
} tmp117_t;

/* Verify the device ID without changing the sensor's configuration. */
int tmp117_init(tmp117_t *sensor, edev_i2c_bus_t *bus, uint8_t address);

/* Read the most recent conversion. Returns EDEV_ERR_IO if the sensor still
 * reports its reset value. The caller must initialize the sensor first. */
int tmp117_read_celsius(tmp117_t *sensor, float *celsius);

#endif
