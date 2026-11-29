#include "edev/drivers/led/ws2812.h"
#include <string.h>

#define CHUNK_LEDS 16

/* For each wire position, which channel to send (0 = R, 1 = G, 2 = B). */
static const uint8_t order_map[6][3] = {
    [WS2812_ORDER_GRB] = {1, 0, 2},
    [WS2812_ORDER_RGB] = {0, 1, 2},
    [WS2812_ORDER_BRG] = {2, 0, 1},
    [WS2812_ORDER_BGR] = {2, 1, 0},
    [WS2812_ORDER_GBR] = {1, 2, 0},
    [WS2812_ORDER_RBG] = {0, 2, 1},
};

static uint8_t scale(uint8_t v, uint8_t brightness) {
    
    return (uint8_t)(((unsigned)v * brightness + 127u) / 255u);
}

int ws2812_init(ws2812_t *w, edev_led_bus_t *bus, uint8_t *frame,
                size_t count, ws2812_order_t order) {

    if (!w || !bus || !frame || count == 0) return EDEV_ERR_INVAL;
    if ((unsigned)order > WS2812_ORDER_RBG) return EDEV_ERR_INVAL;

    w->bus        = bus;
    w->frame      = frame;
    w->count      = count;
    w->order      = order;
    w->brightness = 255;
    memset(frame, 0, WS2812_FRAME_BYTES(count));
    return EDEV_OK;
}

int ws2812_set_pixel(ws2812_t *w, size_t index, uint8_t r, uint8_t g, uint8_t b) {

    if (!w || !w->frame || index >= w->count) return EDEV_ERR_INVAL;
    
    uint8_t *p = &w->frame[index * 3];
    p[0] = r; p[1] = g; p[2] = b;
    return EDEV_OK;
}

int ws2812_set_color(ws2812_t *w, size_t index, uint32_t rgb) {

    return ws2812_set_pixel(w, index, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb);
}

int ws2812_get_pixel(const ws2812_t *w, size_t index, ws2812_rgb_t *out) {

    if (!w || !w->frame || !out || index >= w->count) return EDEV_ERR_INVAL;
    
    const uint8_t *p = &w->frame[index * 3];
    out->r = p[0]; out->g = p[1]; out->b = p[2];
    return EDEV_OK;
}

int ws2812_fill(ws2812_t *w, uint8_t r, uint8_t g, uint8_t b) {

    if (!w || !w->frame) return EDEV_ERR_INVAL;
    
    for (size_t i = 0; i < w->count; i++) {
    
        w->frame[i * 3] = r; w->frame[i * 3 + 1] = g; w->frame[i * 3 + 2] = b;
    }
    
    return EDEV_OK;
}

int ws2812_clear(ws2812_t *w) {

    return ws2812_fill(w, 0, 0, 0);
}

int ws2812_set_brightness(ws2812_t *w, uint8_t brightness) {

    if (!w) return EDEV_ERR_INVAL;
    
    w->brightness = brightness;
    return EDEV_OK;
}

int ws2812_show(ws2812_t *w) {

    if (!w || !w->bus || !w->frame) return EDEV_ERR_INVAL;

    const uint8_t *map = order_map[w->order];
    uint8_t chunk[CHUNK_LEDS * 3];
    size_t n = 0;

    for (size_t i = 0; i < w->count; i++) {
        
        const uint8_t *px = &w->frame[i * 3];
        
        for (int k = 0; k < 3; k++)
            chunk[n + k] = scale(px[map[k]], w->brightness);
        
        n += 3;

        if (n == sizeof chunk || i == w->count - 1) {
        
            int r = edev_led_write(w->bus, chunk, n);
            if (r != EDEV_OK) return r;
            n = 0;
        }
    }
    return edev_led_latch(w->bus);
}

ws2812_rgb_t ws2812_hsv(uint8_t h, uint8_t s, uint8_t v) {

    if (s == 0) return (ws2812_rgb_t){ v, v, v };

    unsigned region = h / 43u;
    unsigned rem    = (h - region * 43u) * 6u;                       /* 0..252 */
    uint8_t  p = (uint8_t)((v * (255u - s)) >> 8);
    uint8_t  q = (uint8_t)((v * (255u - ((s * rem) >> 8))) >> 8);
    uint8_t  t = (uint8_t)((v * (255u - ((s * (255u - rem)) >> 8))) >> 8);

    switch (region) {
    
        case 0:  return (ws2812_rgb_t){ v, t, p };
        case 1:  return (ws2812_rgb_t){ q, v, p };
        case 2:  return (ws2812_rgb_t){ p, v, t };
        case 3:  return (ws2812_rgb_t){ p, q, v };
        case 4:  return (ws2812_rgb_t){ t, p, v };
        default: return (ws2812_rgb_t){ v, p, q };
    }
}