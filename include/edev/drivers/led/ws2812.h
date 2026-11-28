#ifndef EDEV_WS2812_H
#define EDEV_WS2812_H

#include <stdint.h>
#include <stddef.h>
#include "edev/edev_errors.h"
#include "edev/bus/bus_led.h"

/* Order in which the LED expects its three color bytes on the wire.
   WS2812 / WS2812B are GRB. Many WS2811 modules are RGB. */
typedef enum {
    WS2812_ORDER_GRB = 0,
    WS2812_ORDER_RGB,
    WS2812_ORDER_BRG,
    WS2812_ORDER_BGR,
    WS2812_ORDER_GBR,
    WS2812_ORDER_RBG,
} ws2812_order_t;

typedef struct { uint8_t r, g, b; } ws2812_rgb_t;

/* Bytes of frame buffer needed for n LEDs. */
#define WS2812_FRAME_BYTES(n)   ((n) * 3u)
/* Pack 8-bit channels into 0xRRGGBB. */
#define WS2812_RGB(r, g, b)     ((((uint32_t)(r) & 0xFF) << 16) | \
                                 (((uint32_t)(g) & 0xFF) << 8)  | \
                                  ((uint32_t)(b) & 0xFF))

typedef struct {
    edev_led_bus_t *bus;
    uint8_t        *frame;       /* caller-provided, 3 bytes per LED, stored as R,G,B */
    size_t          count;
    ws2812_order_t  order;
    uint8_t         brightness;  /* 0..255, applied when showing; frame is not changed */
} ws2812_t;

/* frame must hold WS2812_FRAME_BYTES(count) bytes and outlive w.
   The frame is cleared to black; nothing is sent until ws2812_show(). */
int ws2812_init(ws2812_t *w, edev_led_bus_t *bus, uint8_t *frame,
                size_t count, ws2812_order_t order);

int  ws2812_set_pixel(ws2812_t *w, size_t index, uint8_t r, uint8_t g, uint8_t b);
int  ws2812_set_color(ws2812_t *w, size_t index, uint32_t rgb);   /* 0xRRGGBB */
int  ws2812_get_pixel(const ws2812_t *w, size_t index, ws2812_rgb_t *out);
int  ws2812_fill(ws2812_t *w, uint8_t r, uint8_t g, uint8_t b);
int  ws2812_clear(ws2812_t *w);
int  ws2812_set_brightness(ws2812_t *w, uint8_t brightness);

/* Send the whole frame (brightness and wire order applied) and latch. */
int  ws2812_show(ws2812_t *w);

/* Hue/saturation/value to RGB, all 8-bit (hue 0..255 wraps the color wheel). */
ws2812_rgb_t ws2812_hsv(uint8_t h, uint8_t s, uint8_t v);

#endif