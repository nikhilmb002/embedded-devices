#include "test.h"
#include "edev/backends/host_mock/spi_mock.h"
#include "edev/bus/spi_dev.h"

static edev_spi_bus_t bus;
static spi_mock_t     mock;

int main(void) {
    spi_mock_init(&bus, &mock);

    edev_spi_dev_t dev;
    edev_spi_dev_init(&dev, &bus, 7);

    /* arg checks */
    CHECK(edev_spi_dev_xfer(NULL, (const uint8_t *)"a", 1, NULL, 0) == EDEV_ERR_INVAL);
    CHECK(edev_spi_dev_xfer(&dev, NULL, 1, NULL, 0) == EDEV_ERR_INVAL);
    CHECK(edev_spi_dev_xfer(&dev, NULL, 0, NULL, 0) == EDEV_ERR_INVAL);

    /* write then read under one CS assertion */
    static const uint8_t tx[] = { 0x9F };
    uint8_t rx[3] = { 0 };
    mock.rx_data[0] = 0xEF; mock.rx_data[1] = 0x40; mock.rx_data[2] = 0x16;
    mock.rx_len = 3;
    CHECK(edev_spi_dev_xfer(&dev, tx, 1, rx, 3) == EDEV_OK);
    CHECK(mock.n_selects == 2);          /* assert + release */
    CHECK(mock.cs_state == 1);           /* released */
    CHECK(mock.log[0].bytes[0] == 0x9F);
    CHECK(rx[0] == 0xEF && rx[1] == 0x40 && rx[2] == 0x16);

    /* CS is released even when the transfer fails */
    mock.fail_next = true;
    int before = mock.n_selects;
    CHECK(edev_spi_dev_xfer(&dev, tx, 1, rx, 3) == EDEV_ERR_IO);
    CHECK(mock.n_selects == before + 2);
    CHECK(mock.cs_state == 1);

    /* xfer2 keeps a single CS assertion */
    mock.rx_len = 0; mock.rx_pos = 0;
    static const uint8_t hdr[] = { 0x02, 0x00, 0x00, 0x00 };
    static const uint8_t data[] = { 0xAA, 0xBB };
    CHECK(edev_spi_dev_xfer2(&dev, hdr, sizeof(hdr), data, sizeof(data), NULL, 0) == EDEV_OK);
    CHECK(mock.cs_state == 1);

    return TEST_SUMMARY();
}