#ifndef EDEV_PICO_LED_PIO_H
#define EDEV_PICO_LED_PIO_H

#include "hardware/pio.h"
#include "edev/bus/bus_led.h"

/* Backend state. The caller provides the storage; it must outlive the bus. */
typedef struct {
    PIO  pio;
    uint sm;
    uint offset;
} edev_pico_led_pio_t;

/* Claims one free state machine on `pio`, loads the WS2812 program and starts
   it on `pin`. hz is the bit rate: pass 800000 (0 also means 800000).
   Returns EDEV_OK, EDEV_ERR_INVAL, or EDEV_ERR_IO if no state machine or
   program space is free. */
int edev_pico_led_pio_init(edev_led_bus_t *bus, edev_pico_led_pio_t *ctx,
                           PIO pio, uint pin, uint32_t hz);

#endif