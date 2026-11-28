#include "edev/backends/host_mock/spi_mock.h"
#include <string.h>

static int mock_write(edev_spi_bus_t *bus, const uint8_t *buf, size_t len) {
    spi_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }
    if (m->n_transfers < SPI_MOCK_LOG_MAX && len <= SPI_MOCK_BYTES_MAX) {
        spi_mock_transfer_t *t = &m->log[m->n_transfers++];
        t->is_read = false;
        t->len = len;
        memcpy(t->bytes, buf, len);
    }
    return EDEV_OK;
}

static int mock_read(edev_spi_bus_t *bus, uint8_t *buf, size_t len) {
    spi_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }
    if (m->n_transfers < SPI_MOCK_LOG_MAX) {
        spi_mock_transfer_t *t = &m->log[m->n_transfers++];
        t->is_read = true;
        t->len = len;
        memset(t->bytes, 0, len < SPI_MOCK_BYTES_MAX ? len : SPI_MOCK_BYTES_MAX);
    }
    for (size_t i = 0; i < len; i++) {
        if (m->rx_pos < m->rx_len)
            buf[i] = m->rx_data[m->rx_pos++];
        else
            buf[i] = 0xFF;
    }
    return EDEV_OK;
}

static int mock_transfer(edev_spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, size_t len) {
    spi_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }
    if (m->n_transfers < SPI_MOCK_LOG_MAX && len <= SPI_MOCK_BYTES_MAX) {
        spi_mock_transfer_t *t = &m->log[m->n_transfers++];
        t->is_read = (rx != NULL);
        t->len = len;
        if (tx) memcpy(t->bytes, tx, len);
        else memset(t->bytes, 0, len);
    }
    if (rx) {
        for (size_t i = 0; i < len; i++) {
            if (m->rx_pos < m->rx_len)
                rx[i] = m->rx_data[m->rx_pos++];
            else
                rx[i] = 0xFF;
        }
    }
    return EDEV_OK;
}

static int mock_select(edev_spi_bus_t *bus, uint8_t cs, bool active) {
    (void)cs;
    spi_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }
    m->cs_state = active ? 0 : 1;
    m->n_selects++;
    return EDEV_OK;
}

static const edev_spi_ops_t mock_ops = {
    .write    = mock_write,
    .read     = mock_read,
    .transfer = mock_transfer,
    .select   = mock_select,
};

void spi_mock_init(edev_spi_bus_t *bus, spi_mock_t *ctx) {
    memset(ctx, 0, sizeof *ctx);
    ctx->cs_state = 1;
    bus->ops = &mock_ops;
    bus->ctx = ctx;
}