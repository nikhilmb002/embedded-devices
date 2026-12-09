#ifndef EDEV_PICO_ONEWIRE_GPIO_H
#define EDEV_PICO_ONEWIRE_GPIO_H

#include <stdint.h>
#include <stdbool.h>
#include "edev/bus/bus_onewire.h"

/* Backend state. The caller provides the storage; it must outlive the bus. */
typedef struct {
    unsigned pin;
    bool strong_pullup;
} edev_pico_onewire_gpio_t;

/*
 * Initialise a bit-banged 1-Wire bus on `pin`.
 * The line is open-drain: an external pull-up (4.7 kOhm typical) is required.
 * The internal pull-up is only a weak backup.
 */
int edev_pico_onewire_gpio_init(edev_onewire_bus_t *bus,
                                edev_pico_onewire_gpio_t *ctx, unsigned pin);

#endif /* EDEV_PICO_ONEWIRE_GPIO_H */
