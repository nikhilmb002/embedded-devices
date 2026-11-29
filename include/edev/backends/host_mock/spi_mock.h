#ifndef EDEV_SPI_MOCK_H
#define EDEV_SPI_MOCK_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/bus/bus_spi.h"

#define SPI_MOCK_LOG_MAX    64
#define SPI_MOCK_BYTES_MAX  4096

typedef struct {
    uint8_t bytes[SPI_MOCK_BYTES_MAX];
    size_t  len;
    bool    is_read;   /* true for a read() call */
} spi_mock_transfer_t;

typedef struct {
    spi_mock_transfer_t log[SPI_MOCK_LOG_MAX];
    int                 n_transfers;

    /* Scripted bytes returned by read()/transfer(). */
    uint8_t             rx_data[SPI_MOCK_BYTES_MAX];
    size_t              rx_len;
    size_t              rx_pos;

    uint8_t             cs_state;   /* 1 = idle high, 0 = asserted low */
    int                 n_selects;
    bool                fail_next;
} spi_mock_t;

/* ctx must outlive the bus. */
void spi_mock_init(edev_spi_bus_t *bus, spi_mock_t *ctx);

#endif /* EDEV_SPI_MOCK_H */