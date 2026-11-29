/* Rainbow on a WS2812 strip. Data in -> GP16, 5 V and GND shared with the Pico. */
#include <stdio.h>
#include "pico/stdlib.h"
#include "edev/backends/pico/led_pio.h"
#include "edev/drivers/led/ws2812.h"

#define LED_PIN   16
#define NUM_LEDS  8

static edev_led_bus_t      bus;
static edev_pico_led_pio_t pio_ctx;
static ws2812_t            strip;
static uint8_t             frame[WS2812_FRAME_BYTES(NUM_LEDS)];
 
int main(void) {

    stdio_init_all();
    sleep_ms(2000);

    int r1 = edev_pico_led_pio_init(&bus, &pio_ctx, pio0, LED_PIN, 800000);
    int r2 = ws2812_init(&strip, &bus, frame, NUM_LEDS, WS2812_ORDER_GRB);
    printf("pio -> %d, strip -> %d\n", r1, r2);
    
    if (r1 != EDEV_OK || r2 != EDEV_OK) while (true) sleep_ms(1000);

    /* Each LED can draw about 60 mA at full white; keep the level low on USB power. */
    ws2812_set_brightness(&strip, 32);

    uint8_t hue = 0;
    while (true) {
    
        for (int i = 0; i < NUM_LEDS; i++) {
    
            ws2812_rgb_t c = ws2812_hsv((uint8_t)(hue + i * (256 / NUM_LEDS)), 255, 255);
            ws2812_set_pixel(&strip, (size_t)i, c.r, c.g, c.b);
        }

        ws2812_show(&strip);
        hue++;
        sleep_ms(20);
    
    }
}