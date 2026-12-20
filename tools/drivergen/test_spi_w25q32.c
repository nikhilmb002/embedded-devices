#include <string.h>

#include "edev/backends/host_mock/flash_sim.h"
#include "edev/drivers/storage/w25q32.h"
#include "edev_generated_w25q32.h"
#include "test.h"

static flash_sim_t sim;

int main(void)
{
    edev_spi_bus_t bus;
    flash_sim_init(&bus, &sim);
    edev_spi_dev_t generated;
    edev_spi_dev_init(&generated, &bus, 7);
    w25q32_t handwritten;
    CHECK(w25q32_init(&handwritten, &bus, 7) == EDEV_OK);

    uint8_t expected[8] = {0};
    uint8_t actual[8] = {0};
    CHECK(w25q32_read_jedec(&handwritten, &expected[0], &expected[1], &expected[2]) == EDEV_OK);
    CHECK(edev_generated_w25q32_read_jedec(&generated, actual) == EDEV_OK);
    CHECK(memcmp(actual, expected, 3) == 0);
    CHECK(!sim.cs_active);

    sim.busy_polls = 1;
    CHECK(w25q32_read_status1(&handwritten, expected) == EDEV_OK);
    sim.busy_polls = 1;
    CHECK(edev_generated_w25q32_read_status1(&generated, actual) == EDEV_OK);
    CHECK(actual[0] == expected[0]);
    CHECK(actual[0] & W25Q32_SR1_BUSY);
    CHECK(!sim.cs_active);

    const uint8_t pattern[] = {0x17, 0xA6, 0x37, 0x00, 0xF9, 0xC0, 0x5A, 0xFF};
    const uint32_t address = UINT32_C(0x0123FC);
    memcpy(&sim.mem[address], pattern, sizeof pattern);
    CHECK(w25q32_fast_read(&handwritten, address, expected, sizeof expected) == EDEV_OK);
    CHECK(edev_generated_w25q32_fast_read(&generated, address, actual, sizeof actual) == EDEV_OK);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);
    CHECK(memcmp(actual, pattern, sizeof actual) == 0);
    CHECK(!sim.cs_active);

    sim.mem[FLASH_SIM_CAPACITY - 1] = 0x5B;
    CHECK(w25q32_fast_read(&handwritten, FLASH_SIM_CAPACITY - 1, expected, 1) == EDEV_OK);
    CHECK(edev_generated_w25q32_fast_read(&generated, FLASH_SIM_CAPACITY - 1, actual, 1) == EDEV_OK);
    CHECK(actual[0] == expected[0] && actual[0] == 0x5B);
    CHECK(edev_generated_w25q32_fast_read(&generated, FLASH_SIM_CAPACITY - 1, actual, 2) == EDEV_ERR_INVAL);
    CHECK(edev_generated_w25q32_fast_read(&generated, FLASH_SIM_CAPACITY, actual, 1) == EDEV_ERR_INVAL);
    CHECK(edev_generated_w25q32_fast_read(&generated, 1, actual, SIZE_MAX) == EDEV_ERR_INVAL);
    CHECK(edev_generated_w25q32_fast_read(&generated, 0, actual, 0) == EDEV_ERR_INVAL);
    CHECK(!sim.cs_active);

    sim.fail_next = true;
    CHECK(edev_generated_w25q32_fast_read(&generated, address, actual, sizeof actual) == EDEV_ERR_IO);
    CHECK(!sim.cs_active);
    CHECK(edev_generated_w25q32_fast_read(&generated, address, actual, sizeof actual) == EDEV_OK);
    return TEST_SUMMARY();
}
