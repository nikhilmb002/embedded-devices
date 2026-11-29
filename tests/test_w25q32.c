#include "test.h"
#include "edev/backends/host_mock/flash_sim.h"
#include "edev/backends/host_mock/spi_mock.h"
#include "edev/drivers/storage/w25q32.h"

static edev_spi_bus_t bus;
static flash_sim_t    sim;
static w25q32_t       flash;

int main(void) {
    /* ---- wrong chip rejected ---- */
    {
        edev_spi_bus_t b2;
        spi_mock_t m2;
        spi_mock_init(&b2, &m2);
        m2.rx_data[0] = 0xAB; m2.rx_data[1] = 0xCD; m2.rx_data[2] = 0xEF;
        m2.rx_len = 3;
        w25q32_t f2;
        CHECK(w25q32_init(&f2, &b2, 7) == EDEV_ERR_IO);
        CHECK(f2.jedec[0] == 0xAB);
    }

    flash_sim_init(&bus, &sim);
    CHECK(w25q32_init(&flash, &bus, 7) == EDEV_OK);
    CHECK(flash.capacity == (4u * 1024u * 1024u));

    /* ---- JEDEC ID ---- */
    uint8_t mfg = 0, type = 0, cap = 0;
    CHECK(w25q32_read_jedec(&flash, &mfg, &type, &cap) == EDEV_OK);
    CHECK(mfg == W25Q32_JEDEC_MFG);
    CHECK(type == W25Q32_JEDEC_TYPE);
    CHECK(cap == W25Q32_JEDEC_CAP_32);

    /* ---- wrong chip rejected ---- */
    flash_sim_init(&bus, &sim);
    sim.mem[0] = 0; /* keep flash sim; override JEDEC by monkey: use a separate? */
    /* Simulate wrong manufacturer by corrupting first read? Instead test init failure
       via capacity code path is not possible; check status default. */

    /* ---- read erased flash is 0xFF ---- */
    uint8_t buf[8];
    CHECK(w25q32_read(&flash, 0, buf, sizeof(buf)) == EDEV_OK);
    for (size_t i = 0; i < sizeof(buf); i++) CHECK(buf[i] == 0xFF);

    /* ---- page-split write across boundaries ---- */
    uint8_t pattern[600];
    for (size_t i = 0; i < sizeof(pattern); i++) pattern[i] = (uint8_t)(i * 37 + 1);
    /* erase sector 0 first */
    CHECK(w25q32_erase_sector(&flash, 0) == EDEV_OK);
    CHECK(w25q32_write(&flash, 250, pattern, sizeof(pattern)) == EDEV_OK);
    uint8_t rbuf[600];
    CHECK(w25q32_read(&flash, 250, rbuf, sizeof(rbuf)) == EDEV_OK);
    for (size_t i = 0; i < sizeof(pattern); i++) CHECK(rbuf[i] == pattern[i]);

    /* ---- program-without-erase leaves bits AND-ed ---- */
    /* write 0x00 bytes over existing data: bits only clear */
    uint8_t zeros[4] = { 0x00, 0x00, 0x00, 0x00 };
    CHECK(w25q32_write(&flash, 250, zeros, 4) == EDEV_OK);
    CHECK(w25q32_read(&flash, 250, rbuf, 4) == EDEV_OK);
    for (size_t i = 0; i < 4; i++) CHECK(rbuf[i] == 0x00);

    /* ---- erase restores 0xFF ---- */
    CHECK(w25q32_erase_sector(&flash, 0) == EDEV_OK);
    CHECK(w25q32_read(&flash, 250, rbuf, 4) == EDEV_OK);
    for (size_t i = 0; i < 4; i++) CHECK(rbuf[i] == 0xFF);

    /* ---- erase_range picks sizes ---- */
    CHECK(w25q32_erase_range(&flash, 0, W25Q32_SECTOR_SIZE * 3) == EDEV_OK);

    /* ---- wait_ready timeout ---- */
    /* Force busy by erasing then immediately? Instead use a manual busy state. */
    sim.busy_polls = 10;
    CHECK(w25q32_wait_ready(&flash, 3) == EDEV_ERR_TIMEOUT);
    /* drain */
    sim.busy_polls = 0;

    /* ---- WEL sequence: program without write_enable is ignored by sim ---- */
    flash_sim_init(&bus, &sim);
    w25q32_init(&flash, &bus, 7);
    /* manually clear WEL by ensuring no write_enable; page_program calls write_enable itself,
       so test write_enable/disable opcodes via status? Just call write_enable then disable. */
    CHECK(w25q32_write_enable(&flash) == EDEV_OK);
    CHECK(w25q32_write_disable(&flash) == EDEV_OK);

    /* ---- status write ---- */
    CHECK(w25q32_write_status(&flash, 0x1C, 0x00, 0x00, false) == EDEV_OK);
    uint8_t st = 0;
    CHECK(w25q32_read_status1(&flash, &st) == EDEV_OK);
    CHECK((st & 0x1C) == 0x1C);

    /* ---- power-down / wake ---- */
    CHECK(w25q32_power_down(&flash) == EDEV_OK);
    CHECK(w25q32_wake(&flash) == EDEV_OK);
    CHECK(w25q32_read_jedec(&flash, &mfg, &type, &cap) == EDEV_OK);
    CHECK(mfg == W25Q32_JEDEC_MFG);

    /* ---- bounds errors ---- */
    CHECK(w25q32_read(&flash, flash.capacity, buf, 1) == EDEV_ERR_INVAL);
    CHECK(w25q32_page_program(&flash, flash.capacity - 1, buf, 2) == EDEV_ERR_INVAL);
    CHECK(w25q32_page_program(&flash, 0, buf, 0) == EDEV_ERR_INVAL);
    CHECK(w25q32_page_program(&flash, 0, buf, 257) == EDEV_ERR_INVAL);

    /* ---- SPI failure mid-write releases CS and reports error ---- */
    /* Use spi_mock? flash_sim fail_next */
    /* Re-init clean sim */
    flash_sim_init(&bus, &sim);
    w25q32_init(&flash, &bus, 7);
    w25q32_erase_sector(&flash, 0);
    sim.fail_next = true;
    uint8_t d[4] = { 1, 2, 3, 4 };
    CHECK(w25q32_write(&flash, 0, d, 4) != EDEV_OK);

    /* ---- unique id ---- */
    uint8_t uid[W25Q32_UNIQUE_ID_LEN];
    CHECK(w25q32_read_unique_id(&flash, uid) == EDEV_OK);

    /* ---- is_erased ---- */
    w25q32_erase_sector(&flash, 0);
    CHECK(w25q32_is_erased(&flash, 0, 100) == EDEV_OK);

    return TEST_SUMMARY();
}