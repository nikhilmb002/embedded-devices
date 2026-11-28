#ifndef EDEV_SPI_DEV_H
#define EDEV_SPI_DEV_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/bus/bus_spi.h"

/* A device on an SPI bus: which bus + which chip-select line. */
typedef struct {
    edev_spi_bus_t *bus;
    uint8_t         cs;
} edev_spi_dev_t;

void edev_spi_dev_init(edev_spi_dev_t *dev, edev_spi_bus_t *bus, uint8_t cs);

/* Raw write/read under one CS assertion. */
int edev_spi_dev_write(edev_spi_dev_t *dev, const uint8_t *buf, size_t len);
int edev_spi_dev_read (edev_spi_dev_t *dev, uint8_t *buf, size_t len);

/* One CS-low transaction: write tx_len bytes, then read rx_len bytes.
   CS is released on every path, including errors. */
int edev_spi_dev_xfer(edev_spi_dev_t *dev,
                      const uint8_t *tx, size_t tx_len,
                      uint8_t *rx, size_t rx_len);

/* Variant with two write buffers (command+address header, then payload) so
   page program needs no temporary copy. Still one CS assertion. */
int edev_spi_dev_xfer2(edev_spi_dev_t *dev,
                       const uint8_t *hdr, size_t hdr_len,
                       const uint8_t *data, size_t data_len,
                       uint8_t *rx, size_t rx_len);

#endif /* EDEV_SPI_DEV_H */