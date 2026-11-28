#ifndef EDEV_BUS_LED_H
#define EDEV_BUS_LED_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/edev_errors.h"

/*
 * Single-wire LED bus (WS2812 and compatible).
 * The backend owns the timing; the driver only supplies bytes.
 */
typedef struct edev_led_bus edev_led_bus_t;

typedef struct {
    /* Stream len bytes out, MSB first, with no gap and no latch. */
    int (*write)(edev_led_bus_t *bus, const uint8_t *buf, size_t len);
    /* Wait until everything is shifted out, then hold the line low long
       enough for the LEDs to latch the new colors. */
    int (*latch)(edev_led_bus_t *bus);
} edev_led_ops_t;

struct edev_led_bus {
    const edev_led_ops_t *ops;      /* set by the backend */
    void *ctx;                      /* backend private data */
};

static inline int edev_led_write(edev_led_bus_t *bus, const uint8_t *buf, size_t len) {
    
    if (!bus || !bus->ops || !buf || len == 0) return EDEV_ERR_INVAL;
    if (!bus->ops->write) return EDEV_ERR_NOSUPPORT;
    return bus->ops->write(bus, buf, len);
}

static inline int edev_led_latch(edev_led_bus_t *bus) {

    if (!bus || !bus->ops) return EDEV_ERR_INVAL;
    if (!bus->ops->latch) return EDEV_ERR_NOSUPPORT;
    return bus->ops->latch(bus);
}

#endif