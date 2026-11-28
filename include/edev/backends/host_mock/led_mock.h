#ifndef EDEV_LED_MOCK_H
#define EDEV_LED_MOCK_H

#include "edev/bus/bus_led.h"

#define LED_MOCK_BYTES_MAX 1024

typedef struct {
    uint8_t pending[LED_MOCK_BYTES_MAX];   /* bytes written since the last latch */
    size_t  pending_len;
    uint8_t frame[LED_MOCK_BYTES_MAX];     /* the last complete frame (copied on latch) */
    size_t  frame_len;
    int     n_writes;                      /* write calls since init */
    int     n_latches;                     /* latch calls since init */
    bool    fail_next;                     /* make the next write or latch return EDEV_ERR_IO */
} led_mock_t;

/* ctx must outlive the bus. */
void led_mock_init(edev_led_bus_t *bus, led_mock_t *ctx);

#endif