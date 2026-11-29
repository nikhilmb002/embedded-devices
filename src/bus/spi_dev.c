#include "edev/bus/spi_dev.h"

void edev_spi_dev_init(edev_spi_dev_t *dev, edev_spi_bus_t *bus, uint8_t cs) {
    if (!dev) return;
    dev->bus = bus;
    dev->cs  = cs;
}

int edev_spi_dev_write(edev_spi_dev_t *dev, const uint8_t *buf, size_t len) {
    if (!dev || !dev->bus || !buf || len == 0) return EDEV_ERR_INVAL;
    int r = edev_spi_select(dev->bus, dev->cs, true);
    if (r != EDEV_OK) return r;
    r = edev_spi_write(dev->bus, buf, len);
    int r2 = edev_spi_select(dev->bus, dev->cs, false);
    if (r != EDEV_OK) return r;
    return r2;
}

int edev_spi_dev_read(edev_spi_dev_t *dev, uint8_t *buf, size_t len) {
    if (!dev || !dev->bus || !buf || len == 0) return EDEV_ERR_INVAL;
    int r = edev_spi_select(dev->bus, dev->cs, true);
    if (r != EDEV_OK) return r;
    r = edev_spi_read(dev->bus, buf, len);
    int r2 = edev_spi_select(dev->bus, dev->cs, false);
    if (r != EDEV_OK) return r;
    return r2;
}

int edev_spi_dev_xfer(edev_spi_dev_t *dev,
                      const uint8_t *tx, size_t tx_len,
                      uint8_t *rx, size_t rx_len) {
    if (!dev || !dev->bus) return EDEV_ERR_INVAL;
    if (tx_len > 0 && !tx) return EDEV_ERR_INVAL;
    if (rx_len > 0 && !rx) return EDEV_ERR_INVAL;
    if (tx_len == 0 && rx_len == 0) return EDEV_ERR_INVAL;

    int r = edev_spi_select(dev->bus, dev->cs, true);
    if (r != EDEV_OK) return r;

    if (tx_len > 0) {
        r = edev_spi_write(dev->bus, tx, tx_len);
        if (r != EDEV_OK) {
            (void)edev_spi_select(dev->bus, dev->cs, false);
            return r;
        }
    }
    if (rx_len > 0) {
        r = edev_spi_read(dev->bus, rx, rx_len);
    }

    int r2 = edev_spi_select(dev->bus, dev->cs, false);
    if (r != EDEV_OK) return r;
    return r2;
}

int edev_spi_dev_xfer2(edev_spi_dev_t *dev,
                       const uint8_t *hdr, size_t hdr_len,
                       const uint8_t *data, size_t data_len,
                       uint8_t *rx, size_t rx_len) {
    if (!dev || !dev->bus) return EDEV_ERR_INVAL;
    if (hdr_len > 0 && !hdr) return EDEV_ERR_INVAL;
    if (data_len > 0 && !data) return EDEV_ERR_INVAL;
    if (rx_len > 0 && !rx) return EDEV_ERR_INVAL;
    if (hdr_len == 0 && data_len == 0 && rx_len == 0) return EDEV_ERR_INVAL;

    int r = edev_spi_select(dev->bus, dev->cs, true);
    if (r != EDEV_OK) return r;

    if (hdr_len > 0) {
        r = edev_spi_write(dev->bus, hdr, hdr_len);
        if (r != EDEV_OK) {
            (void)edev_spi_select(dev->bus, dev->cs, false);
            return r;
        }
    }
    if (data_len > 0) {
        r = edev_spi_write(dev->bus, data, data_len);
        if (r != EDEV_OK) {
            (void)edev_spi_select(dev->bus, dev->cs, false);
            return r;
        }
    }
    if (rx_len > 0) {
        r = edev_spi_read(dev->bus, rx, rx_len);
    }

    int r2 = edev_spi_select(dev->bus, dev->cs, false);
    if (r != EDEV_OK) return r;
    return r2;
}