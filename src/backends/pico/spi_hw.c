#include "edev/backends/pico/spi_hw.h"
#include "pico/stdlib.h"

static int pico_write(edev_spi_bus_t *bus, const uint8_t *buf, size_t len) {
    spi_inst_t *inst = (spi_inst_t *)bus->ctx;
    int r = spi_write_blocking(inst, buf, (size_t)len);
    if (r != (int)len) return EDEV_ERR_IO;
    return EDEV_OK;
}

static int pico_read(edev_spi_bus_t *bus, uint8_t *buf, size_t len) {
    spi_inst_t *inst = (spi_inst_t *)bus->ctx;
    int r = spi_read_blocking(inst, 0xFF, buf, (size_t)len);
    if (r != (int)len) return EDEV_ERR_IO;
    return EDEV_OK;
}

static int pico_transfer(edev_spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, size_t len) {
    spi_inst_t *inst = (spi_inst_t *)bus->ctx;
    /* spi_write_read_blocking needs non-NULL buffers; fall back to write/read. */
    if (tx && rx) {
        int r = spi_write_read_blocking(inst, tx, rx, (size_t)len);
        if (r != (int)len) return EDEV_ERR_IO;
    } else if (tx) {
        int r = spi_write_blocking(inst, tx, (size_t)len);
        if (r != (int)len) return EDEV_ERR_IO;
    } else if (rx) {
        int r = spi_read_blocking(inst, 0xFF, rx, (size_t)len);
        if (r != (int)len) return EDEV_ERR_IO;
    }
    return EDEV_OK;
}

static int pico_select(edev_spi_bus_t *bus, uint8_t cs, bool active) {
    (void)bus;
    gpio_init(cs);
    gpio_set_dir(cs, GPIO_OUT);
    gpio_put(cs, active ? 0 : 1);   /* active low */
    return EDEV_OK;
}

static const edev_spi_ops_t pico_ops = {
    .write    = pico_write,
    .read     = pico_read,
    .transfer = pico_transfer,
    .select   = pico_select,
};

int edev_pico_spi_init(edev_spi_bus_t *bus, spi_inst_t *inst,
                       const edev_pico_spi_pins_t *pins,
                       uint32_t hz, uint8_t mode, bool msb_first) {
    if (!bus || !inst || !pins) return EDEV_ERR_INVAL;
    if (mode > 3) return EDEV_ERR_INVAL;
    if (hz == 0) hz = 1000000;

    spi_init(inst, hz);
    spi_set_format(inst, 8,
                   (spi_cpha_t)(mode & 1u),
                   (spi_cpol_t)((mode >> 1) & 1u),
                   msb_first ? SPI_MSB_FIRST : SPI_LSB_FIRST);

    gpio_set_function(pins->sck,  GPIO_FUNC_SPI);
    gpio_set_function(pins->mosi, GPIO_FUNC_SPI);
    gpio_set_function(pins->miso, GPIO_FUNC_SPI);

    gpio_init(pins->cs);
    gpio_set_dir(pins->cs, GPIO_OUT);
    gpio_put(pins->cs, 1);   /* idle high */

    bus->ops = &pico_ops;
    bus->ctx = inst;
    return EDEV_OK;
}