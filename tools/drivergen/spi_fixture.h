#ifndef EDEV_DRIVERGEN_SPI_FIXTURE_H
#define EDEV_DRIVERGEN_SPI_FIXTURE_H

#include <stdio.h>
#include <string.h>

#include "edev/bus/bus_spi.h"

enum spi_phase { SPI_ASSERT, SPI_WRITE, SPI_READ, SPI_RELEASE, SPI_DONE };

typedef struct {
    uint8_t cs;
    const uint8_t *tx;
    size_t tx_length;
    const uint8_t *rx;
    size_t rx_length;
    enum spi_phase failure;
    enum spi_phase next;
    bool mismatch;
} spi_fixture_t;

static int spi_fixture_expect(spi_fixture_t *fixture, enum spi_phase phase, bool matches)
{
    static const char *const phases[] = {"assert CS", "write header", "read response", "release CS", "done"};
    if (fixture->next != phase || !matches) {
        fprintf(stderr, "SPI fixture expected %s, got %s%s\n", phases[fixture->next],
                phases[phase], matches ? "" : " with different arguments or bytes");
        fixture->mismatch = true;
        return EDEV_ERR_IO;
    }
    if (fixture->failure == phase) {
        fixture->next = phase == SPI_ASSERT || phase == SPI_RELEASE ? SPI_DONE : SPI_RELEASE;
        return EDEV_ERR_IO;
    }
    fixture->next = phase + 1;
    return EDEV_OK;
}

static int spi_fixture_select(edev_spi_bus_t *bus, uint8_t cs, bool active)
{
    spi_fixture_t *fixture = bus->ctx;
    return spi_fixture_expect(fixture, active ? SPI_ASSERT : SPI_RELEASE, cs == fixture->cs);
}

static int spi_fixture_write(edev_spi_bus_t *bus, const uint8_t *data, size_t length)
{
    spi_fixture_t *fixture = bus->ctx;
    return spi_fixture_expect(fixture, SPI_WRITE,
                              length == fixture->tx_length && memcmp(data, fixture->tx, length) == 0);
}

static int spi_fixture_read(edev_spi_bus_t *bus, uint8_t *data, size_t length)
{
    spi_fixture_t *fixture = bus->ctx;
    int result = spi_fixture_expect(fixture, SPI_READ, length == fixture->rx_length);
    if (result == EDEV_OK) memcpy(data, fixture->rx, length);
    return result;
}

static const edev_spi_ops_t spi_fixture_ops = {
    .select = spi_fixture_select, .write = spi_fixture_write, .read = spi_fixture_read,
};

#endif
