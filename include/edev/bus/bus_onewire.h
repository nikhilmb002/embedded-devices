#ifndef EDEV_BUS_ONEWIRE_H
#define EDEV_BUS_ONEWIRE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/edev_errors.h"

/*
 * 1-Wire bus abstraction (DS18B20 and compatible devices).
 * The backend owns the microsecond timing; the driver only supplies bits.
 * The data line needs an external pull-up (4.7 kOhm typical).
 */
typedef struct edev_onewire_bus edev_onewire_bus_t;

typedef struct {
    /* Reset/presence pulse. On success *present tells whether a device answered. */
    int (*reset)(edev_onewire_bus_t *bus, bool *present);
    /* Write one bit (LSB-first byte helpers live in onewire_dev.h). */
    int (*write_bit)(edev_onewire_bus_t *bus, bool bit);
    /* Read one bit. */
    int (*read_bit)(edev_onewire_bus_t *bus, bool *bit);
    /* Optional: hold the line high with a strong pull-up (parasite power). */
    int (*set_pullup)(edev_onewire_bus_t *bus, bool on);
} edev_onewire_ops_t;

struct edev_onewire_bus {
    const edev_onewire_ops_t *ops;   /* set by the backend */
    void *ctx;                       /* backend private data */
};

static inline int edev_onewire_reset(edev_onewire_bus_t *bus, bool *present) {
    if (!bus || !bus->ops || !present) return EDEV_ERR_INVAL;
    if (!bus->ops->reset) return EDEV_ERR_NOSUPPORT;
    return bus->ops->reset(bus, present);
}

static inline int edev_onewire_write_bit(edev_onewire_bus_t *bus, bool bit) {
    if (!bus || !bus->ops) return EDEV_ERR_INVAL;
    if (!bus->ops->write_bit) return EDEV_ERR_NOSUPPORT;
    return bus->ops->write_bit(bus, bit);
}

static inline int edev_onewire_read_bit(edev_onewire_bus_t *bus, bool *bit) {
    if (!bus || !bus->ops || !bit) return EDEV_ERR_INVAL;
    if (!bus->ops->read_bit) return EDEV_ERR_NOSUPPORT;
    return bus->ops->read_bit(bus, bit);
}

static inline int edev_onewire_set_pullup(edev_onewire_bus_t *bus, bool on) {
    if (!bus || !bus->ops) return EDEV_ERR_INVAL;
    if (!bus->ops->set_pullup) return EDEV_ERR_NOSUPPORT;
    return bus->ops->set_pullup(bus, on);
}

#endif /* EDEV_BUS_ONEWIRE_H */
