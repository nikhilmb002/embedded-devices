#ifndef EDEV_BUS_SPI_H
#define EDEV_BUS_SPI_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/edev_errors.h"

/*
 * SPI bus abstraction. The backend owns the hardware; the driver only supplies
 * bytes. Chip select is controlled explicitly so one transaction can span
 * several transfers (command + address, then data).
 *
 * Pin name aliases (vendors label the same pins differently):
 *   MOSI = DI / SI / SDI / IO0 / DIN  (Pico TX)
 *   MISO = DO / SO / SDO / IO1 / DOUT (Pico RX)
 *   SCK  = CLK / SCLK
 *   CS   = /CS / CSn / SS / NSS
 * A module's "DO" connects to the Pico's MISO/RX pin and "DI" to MOSI/TX.
 */

typedef struct edev_spi_bus edev_spi_bus_t;

typedef struct {
    /* Write len bytes, discarding anything received. */
    int (*write)(edev_spi_bus_t *bus, const uint8_t *buf, size_t len);
    /* Clock len bytes of 0xFF and capture what comes back. */
    int (*read)(edev_spi_bus_t *bus, uint8_t *buf, size_t len);
    /* Full-duplex: send tx, receive rx, both len bytes. */
    int (*transfer)(edev_spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, size_t len);
    /* Assert (active=true) or release (active=false) chip select for `cs`. */
    int (*select)(edev_spi_bus_t *bus, uint8_t cs, bool active);
} edev_spi_ops_t;

struct edev_spi_bus {
    const edev_spi_ops_t *ops;
    void *ctx;
};

static inline int edev_spi_write(edev_spi_bus_t *bus, const uint8_t *buf, size_t len) {
    if (!bus || !bus->ops || !buf || len == 0) return EDEV_ERR_INVAL;
    if (!bus->ops->write) return EDEV_ERR_NOSUPPORT;
    return bus->ops->write(bus, buf, len);
}

static inline int edev_spi_read(edev_spi_bus_t *bus, uint8_t *buf, size_t len) {
    if (!bus || !bus->ops || !buf || len == 0) return EDEV_ERR_INVAL;
    if (!bus->ops->read) return EDEV_ERR_NOSUPPORT;
    return bus->ops->read(bus, buf, len);
}

static inline int edev_spi_transfer(edev_spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, size_t len) {
    if (!bus || !bus->ops || len == 0) return EDEV_ERR_INVAL;
    if (!tx && !rx) return EDEV_ERR_INVAL;
    if (!bus->ops->transfer) return EDEV_ERR_NOSUPPORT;
    return bus->ops->transfer(bus, tx, rx, len);
}

static inline int edev_spi_select(edev_spi_bus_t *bus, uint8_t cs, bool active) {
    if (!bus || !bus->ops) return EDEV_ERR_INVAL;
    if (!bus->ops->select) return EDEV_ERR_NOSUPPORT;
    return bus->ops->select(bus, cs, active);
}

#endif /* EDEV_BUS_SPI_H */