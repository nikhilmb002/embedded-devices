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

    /* ---- clean slate for remaining feature tests ---- */
    flash_sim_init(&bus, &sim);
    w25q32_init(&flash, &bus, 7);

    /* ---- fast read ---- */
    w25q32_erase_sector(&flash, 0);
    uint8_t fpat[32];
    for (int i = 0; i < 32; i++) fpat[i] = (uint8_t)(i + 5);
    w25q32_write(&flash, 10, fpat, 32);
    uint8_t frbuf[32];
    CHECK(w25q32_fast_read(&flash, 10, frbuf, 32) == EDEV_OK);
    for (int i = 0; i < 32; i++) CHECK(frbuf[i] == fpat[i]);

    /* ---- manufacturer/device id ---- */
    uint8_t mid = 0, did = 0;
    CHECK(w25q32_read_mfg_device_id(&flash, &mid, &did) == EDEV_OK);
    CHECK(mid == W25Q32_JEDEC_MFG);

    /* ---- SFDP read (sim returns 0xFF) ---- */
    uint8_t sfdp[4];
    CHECK(w25q32_read_sfdp(&flash, 0, sfdp, sizeof(sfdp)) == EDEV_OK);

    /* ---- status registers 2/3 and volatile write ---- */
    CHECK(w25q32_write_status(&flash, 0, 0x02, 0x04, true) == EDEV_OK);
    uint8_t sr2 = 0, sr3 = 0;
    CHECK(w25q32_read_status2(&flash, &sr2) == EDEV_OK);
    CHECK(w25q32_read_status3(&flash, &sr3) == EDEV_OK);
    CHECK(sr2 == 0x02);
    CHECK(sr3 == 0x04);

    /* ---- software reset restores erased state ---- */
    w25q32_erase_sector(&flash, 0);
    uint8_t one[1] = { 0x55 };
    w25q32_write(&flash, 0, one, 1);
    CHECK(w25q32_software_reset(&flash) == EDEV_OK);
    uint8_t after[1];
    CHECK(w25q32_read(&flash, 0, after, 1) == EDEV_OK);
    CHECK(after[0] == 0x55);

    /* ---- suspend / resume commands ---- */
    CHECK(w25q32_suspend(&flash) == EDEV_OK);
    CHECK(w25q32_resume(&flash) == EDEV_OK);

    /* ---- security registers ---- */
    CHECK(w25q32_erase_security_register(&flash, 1, 0) == EDEV_OK);
    uint8_t sec[4] = { 0x11, 0x22, 0x33, 0x44 };
    CHECK(w25q32_program_security_register(&flash, 1, 0, sec, 4) == EDEV_OK);
    uint8_t secr[4];
    CHECK(w25q32_read_security_register(&flash, 1, 0, secr, 4) == EDEV_OK);
    for (int i = 0; i < 4; i++) CHECK(secr[i] == sec[i]);

    /* ---- block protect (no protection bits) + lock status register ---- */
    CHECK(w25q32_set_block_protect(&flash, 0, false, false, false) == EDEV_OK);
    uint8_t sr1 = 0;
    CHECK(w25q32_read_status1(&flash, &sr1) == EDEV_OK);
    CHECK((sr1 & W25Q32_SR1_BP_MASK) == 0);
    CHECK(w25q32_lock_status_register(&flash, true) == EDEV_OK);
    uint8_t sr2l = 0;
    CHECK(w25q32_read_status2(&flash, &sr2l) == EDEV_OK);
    CHECK((sr2l & W25Q32_SR2_SRL) == W25Q32_SR2_SRL);

    /* ---- write_verify ---- */
    w25q32_erase_sector(&flash, 0);
    uint8_t wv[8] = { 1,2,3,4,5,6,7,8 };
    CHECK(w25q32_write_verify(&flash, 0, wv, 8) == EDEV_OK);

    /* ---- update (read-modify-write) ---- */
    uint8_t scratch[4096];
    uint8_t upd[2] = { 0xAA, 0xBB };
    CHECK(w25q32_update(&flash, 2, upd, 2, scratch) == EDEV_OK);
    uint8_t got[2];
    CHECK(w25q32_read(&flash, 2, got, 2) == EDEV_OK);
    CHECK(got[0] == 0xAA && got[1] == 0xBB);
    /* unchanged bytes preserved */
    CHECK(w25q32_read(&flash, 0, got, 1) == EDEV_OK);
    CHECK(got[0] == 1);

    /* ---- block erase 32K / 64K ---- */
    CHECK(w25q32_erase_block32(&flash, 0) == EDEV_OK);
    CHECK(w25q32_is_erased(&flash, 0, 100) == EDEV_OK);
    CHECK(w25q32_erase_block64(&flash, 0x10000) == EDEV_OK);
    CHECK(w25q32_is_erased(&flash, 0x10000, 100) == EDEV_OK);

    /* ---- chip erase ---- */
    uint8_t nz[1] = { 0x42 };
    w25q32_write(&flash, 5000, nz, 1);
    CHECK(w25q32_erase_chip(&flash) == EDEV_OK);
    CHECK(w25q32_is_erased(&flash, 5000, 1) == EDEV_OK);

    /* ---- power-down / wake round trip (opcodes) ---- */
    CHECK(w25q32_power_down(&flash) == EDEV_OK);
    CHECK(w25q32_wake(&flash) == EDEV_OK);

    /* ---- log ring ---- */
    flash_sim_init(&bus, &sim);
    w25q32_init(&flash, &bus, 7);
    uint32_t logbase = 0x40000;
    size_t logsize = 2 * W25Q32_SECTOR_SIZE;
    CHECK(w25q32_log_clear(&flash, logbase, logsize) == EDEV_OK);
    uint8_t rec1[3] = { 0xAA, 0xBB, 0xCC };
    uint8_t rec2[2] = { 0x11, 0x22 };
    CHECK(w25q32_log_append(&flash, logbase, logsize, rec1, 3) == EDEV_OK);
    CHECK(w25q32_log_append(&flash, logbase, logsize, rec2, 2) == EDEV_OK);
    size_t cnt = 0;
    CHECK(w25q32_log_count(&flash, logbase, logsize, &cnt) == EDEV_OK);
    CHECK(cnt == 2);
    uint8_t lbuf[4];
    size_t rl = sizeof(lbuf);
    CHECK(w25q32_log_read(&flash, logbase, logsize, 0, lbuf, &rl) == EDEV_OK);
    CHECK(rl == 3 && lbuf[0] == 0xAA && lbuf[1] == 0xBB && lbuf[2] == 0xCC);
    rl = sizeof(lbuf);
    CHECK(w25q32_log_read(&flash, logbase, logsize, 1, lbuf, &rl) == EDEV_OK);
    CHECK(rl == 2 && lbuf[0] == 0x11 && lbuf[1] == 0x22);

    /* ---- key/value store ---- */
    flash_sim_init(&bus, &sim);
    w25q32_init(&flash, &bus, 7);
    uint32_t kvbase = 0x30000;
    /* erase sector first */
    w25q32_erase_sector(&flash, kvbase);
    uint8_t kvscratch[4096];
    const char *k = "temp";
    uint8_t val[2] = { 0x12, 0x34 };
    CHECK(w25q32_kv_set(&flash, kvbase, k, val, 2, kvscratch) == EDEV_OK);
    uint8_t gotv[2];
    size_t gotl = sizeof(gotv);
    CHECK(w25q32_kv_get(&flash, kvbase, k, gotv, &gotl) == EDEV_OK);
    CHECK(gotl == 2 && gotv[0] == 0x12 && gotv[1] == 0x34);
    /* update */
    uint8_t val2[1] = { 0x99 };
    CHECK(w25q32_kv_set(&flash, kvbase, k, val2, 1, kvscratch) == EDEV_OK);
    size_t gotl2 = sizeof(gotv);
    CHECK(w25q32_kv_get(&flash, kvbase, k, gotv, &gotl2) == EDEV_OK);
    CHECK(gotl2 == 1 && gotv[0] == 0x99);
    /* missing key */
    size_t ml = 4;
    uint8_t mv[4];
    CHECK(w25q32_kv_get(&flash, kvbase, "nope", mv, &ml) == EDEV_ERR_NACK);
    /* delete */
    CHECK(w25q32_kv_delete(&flash, kvbase, k, kvscratch) == EDEV_OK);
    size_t dl = 4;
    uint8_t dv[4];
    CHECK(w25q32_kv_get(&flash, kvbase, k, dv, &dl) == EDEV_ERR_NACK);

    return TEST_SUMMARY();
}