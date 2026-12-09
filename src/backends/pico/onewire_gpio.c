#include "edev/backends/pico/onewire_gpio.h"
#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"

/*
 * 1-Wire timing at standard speed.
 * Slots are 60..120 us; these values stay inside that window.
 */
#define OW_RESET_LOW_US      480
#define OW_RESET_SAMPLE_US    70
#define OW_RESET_TAIL_US     410
#define OW_WRITE1_LOW_US       2
#define OW_WRITE0_LOW_US      60
#define OW_WRITE_RECOVER_US    5
#define OW_READ_LOW_US         2
#define OW_READ_SAMPLE_US     10
#define OW_SLOT_US            65

static inline void line_low(edev_pico_onewire_gpio_t *c) {
    gpio_put(c->pin, 0);
    gpio_set_dir(c->pin, GPIO_OUT);
}

static inline void line_release(edev_pico_onewire_gpio_t *c) {
    gpio_set_dir(c->pin, GPIO_IN);
}

static int gpio_reset(edev_onewire_bus_t *bus, bool *present) {
    if (!bus || !bus->ctx || !present) return EDEV_ERR_INVAL;

    edev_pico_onewire_gpio_t *c = bus->ctx;
    uint32_t save = save_and_disable_interrupts();

    line_low(c);
    busy_wait_us_32(OW_RESET_LOW_US);
    line_release(c);
    busy_wait_us_32(OW_RESET_SAMPLE_US);
    bool high = gpio_get(c->pin);
    busy_wait_us_32(OW_RESET_TAIL_US);

    restore_interrupts(save);
    *present = !high;
    return EDEV_OK;
}

static int gpio_write_bit(edev_onewire_bus_t *bus, bool bit) {
    if (!bus || !bus->ctx) return EDEV_ERR_INVAL;

    edev_pico_onewire_gpio_t *c = bus->ctx;
    uint32_t save = save_and_disable_interrupts();

    line_low(c);
    if (bit) {
        busy_wait_us_32(OW_WRITE1_LOW_US);
        line_release(c);
        busy_wait_us_32(OW_SLOT_US - OW_WRITE1_LOW_US);
    } else {
        busy_wait_us_32(OW_WRITE0_LOW_US);
        line_release(c);
        busy_wait_us_32(OW_WRITE_RECOVER_US);
    }

    restore_interrupts(save);
    return EDEV_OK;
}

static int gpio_read_bit(edev_onewire_bus_t *bus, bool *bit) {
    if (!bus || !bus->ctx || !bit) return EDEV_ERR_INVAL;

    edev_pico_onewire_gpio_t *c = bus->ctx;
    uint32_t save = save_and_disable_interrupts();

    line_low(c);
    busy_wait_us_32(OW_READ_LOW_US);
    line_release(c);
    busy_wait_us_32(OW_READ_SAMPLE_US);
    *bit = gpio_get(c->pin);
    busy_wait_us_32(OW_SLOT_US - OW_READ_LOW_US - OW_READ_SAMPLE_US);

    restore_interrupts(save);
    return EDEV_OK;
}

static int gpio_set_pullup(edev_onewire_bus_t *bus, bool on) {
    if (!bus || !bus->ctx) return EDEV_ERR_INVAL;

    edev_pico_onewire_gpio_t *c = bus->ctx;
    if (on) {
        gpio_put(c->pin, 1);
        gpio_set_dir(c->pin, GPIO_OUT);
    } else {
        line_release(c);
    }
    c->strong_pullup = on;
    return EDEV_OK;
}

static const edev_onewire_ops_t gpio_ops = {
    .reset      = gpio_reset,
    .write_bit  = gpio_write_bit,
    .read_bit   = gpio_read_bit,
    .set_pullup = gpio_set_pullup,
};

int edev_pico_onewire_gpio_init(edev_onewire_bus_t *bus,
                                edev_pico_onewire_gpio_t *ctx, unsigned pin) {
    if (!bus || !ctx) return EDEV_ERR_INVAL;
    if (pin >= NUM_BANK0_GPIOS) return EDEV_ERR_INVAL;

    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);

    ctx->pin = pin;
    ctx->strong_pullup = false;

    bus->ops = &gpio_ops;
    bus->ctx = ctx;
    return EDEV_OK;
}
