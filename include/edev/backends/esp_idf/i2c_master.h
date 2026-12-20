#ifndef EDEV_ESP_IDF_I2C_MASTER_H
#define EDEV_ESP_IDF_I2C_MASTER_H

#include "driver/i2c_master.h"
#include "edev/bus/bus_i2c.h"

typedef struct {
    i2c_master_dev_handle_t device;
    uint8_t address;
    int timeout_ms;
    uint8_t pointer;
    bool pointer_pending;
} edev_espidf_i2c_t;

/* Adapt a caller-owned synchronous ESP-IDF device with a matching 7-bit
 * address. Keep the context and device alive while the bus is in use.
 *
 * A one-byte write with no STOP stages a register pointer. The next read
 * must use the same address and end with STOP. ESP-IDF performs both
 * operations together, so a bus failure is reported by that read.
 * Serialize access across the pair of calls and use one adapter per device. */
int edev_espidf_i2c_init(edev_i2c_bus_t *bus, edev_espidf_i2c_t *context,
                        i2c_master_dev_handle_t device, uint8_t address, int timeout_ms);

#endif
