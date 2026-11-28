#include "edev/backends/pico/led_pio.h"
#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include "ws2812.pio.h"            /* generated from ws2812.pio at build time */

/* Reset gap. WS2812B needs 50 us, newer WS2812 parts up to 280 us. The last
   byte is still being shifted out when the FIFO runs empty (10 us), so this
   leaves a safe margin on top of 280 us. */
#define LATCH_US 350

static int pio_led_write(edev_led_bus_t *bus, const uint8_t *buf, size_t len) {

    edev_pico_led_pio_t *c = bus->ctx;
    
    for (size_t i = 0; i < len; i++)
        pio_sm_put_blocking(c->pio, c->sm, (uint32_t)buf[i] << 24);
    return EDEV_OK;
}

static int pio_led_latch(edev_led_bus_t *bus) {

    edev_pico_led_pio_t *c = bus->ctx;
    
    while (!pio_sm_is_tx_fifo_empty(c->pio, c->sm))
        tight_loop_contents();
    
        busy_wait_us(LATCH_US);
    return EDEV_OK;
}

static const edev_led_ops_t pio_ops = {
    .write = pio_led_write,
    .latch = pio_led_latch,
};

int edev_pico_led_pio_init(edev_led_bus_t *bus, edev_pico_led_pio_t *ctx,
                           PIO pio, uint pin, uint32_t hz) {

    if (!bus || !ctx || !pio) return EDEV_ERR_INVAL;
    if (hz == 0) hz = 800000;

    int sm = pio_claim_unused_sm(pio, false);
    if (sm < 0) return EDEV_ERR_IO;
    if (!pio_can_add_program(pio, &ws2812_program)) {

        pio_sm_unclaim(pio, (uint)sm);
        return EDEV_ERR_IO;
    }
    uint offset = pio_add_program(pio, &ws2812_program);

    pio_gpio_init(pio, pin);
    pio_sm_set_consecutive_pindirs(pio, (uint)sm, pin, 1, true);

    pio_sm_config cfg = ws2812_program_get_default_config(offset);
    sm_config_set_sideset_pins(&cfg, pin);
    sm_config_set_out_shift(&cfg, false, true, 8);          /* MSB first, autopull every 8 bits */
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);        /* 8-deep TX FIFO */
    float div = (float)clock_get_hz(clk_sys) /
                ((float)hz * (ws2812_T1 + ws2812_T2 + ws2812_T3));
    sm_config_set_clkdiv(&cfg, div);

    pio_sm_init(pio, (uint)sm, offset, &cfg);
    pio_sm_set_enabled(pio, (uint)sm, true);

    ctx->pio    = pio;
    ctx->sm     = (uint)sm;
    ctx->offset = offset;
    bus->ops    = &pio_ops;
    bus->ctx    = ctx;
    return EDEV_OK;
}