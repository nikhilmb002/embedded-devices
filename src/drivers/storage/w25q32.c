#include "edev/drivers/storage/w25q32.h"
#include "edev/edev_delay.h"
#include <string.h>

static uint32_t security_base(uint8_t reg) {
    /* Security registers live at 4 KB slots starting at 0x1000. */
    return (uint32_t)reg * 0x1000u;
}

static int cmd_only(w25q32_t *f, uint8_t cmd) {
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

static int cmd_addr(w25q32_t *f, uint8_t cmd, uint32_t addr) {
    uint8_t buf[4] = { cmd, (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)addr };
    return edev_spi_dev_write(&f->dev, buf, sizeof(buf));
}

static int read_with_cmd(w25q32_t *f, uint8_t cmd, uint32_t addr,
                         uint8_t *buf, size_t len, size_t dummy) {
    if (!f || !buf || len == 0) return EDEV_ERR_INVAL;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;

    uint8_t hdr[8];
    size_t hlen = 0;
    hdr[hlen++] = cmd;
    hdr[hlen++] = (uint8_t)(addr >> 16);
    hdr[hlen++] = (uint8_t)(addr >> 8);
    hdr[hlen++] = (uint8_t)addr;
    for (size_t i = 0; i < dummy; i++) hdr[hlen++] = 0xFF;

    int r = edev_spi_dev_xfer(&f->dev, hdr, hlen, buf, len);
    return r;
}

int w25q32_init(w25q32_t *f, edev_spi_bus_t *bus, uint8_t cs) {
    if (!f || !bus) return EDEV_ERR_INVAL;
    memset(f, 0, sizeof *f);
    edev_spi_dev_init(&f->dev, bus, cs);
    f->capacity = W25Q32_CAPACITY;

    /* Wake from power-down (ignored if already awake). */
    uint8_t wake = W25Q32_CMD_RELEASE_POWER_DOWN;
    (void)edev_spi_dev_write(&f->dev, &wake, 1);
    edev_delay_ms(1);

    uint8_t mfg = 0, type = 0, cap = 0;
    int r = w25q32_read_jedec(f, &mfg, &type, &cap);
    if (r != EDEV_OK) return r;

    f->jedec[0] = mfg;
    f->jedec[1] = type;
    f->jedec[2] = cap;

    if (mfg != W25Q32_JEDEC_MFG) return EDEV_ERR_IO;

    /* Capacity from ID: 2^cap bytes (cap is the JEDEC capacity code). */
    if (cap >= 16 && cap <= 24) f->capacity = 1u << cap;
    else f->capacity = W25Q32_CAPACITY;

    return EDEV_OK;
}

int w25q32_read_jedec(w25q32_t *f, uint8_t *mfg, uint8_t *type, uint8_t *capacity) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_JEDEC_ID;
    uint8_t rx[3] = { 0, 0, 0 };
    int r = edev_spi_dev_xfer(&f->dev, &cmd, 1, rx, 3);
    if (r != EDEV_OK) return r;
    if (mfg) *mfg = rx[0];
    if (type) *type = rx[1];
    if (capacity) *capacity = rx[2];
    f->jedec[0] = rx[0]; f->jedec[1] = rx[1]; f->jedec[2] = rx[2];
    return EDEV_OK;
}

int w25q32_read_mfg_device_id(w25q32_t *f, uint8_t *mfg, uint8_t *device_id) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t hdr[4] = { W25Q32_CMD_MFG_DEVICE_ID, 0x00, 0x00, 0x00 };
    uint8_t rx[2] = { 0, 0 };
    int r = edev_spi_dev_xfer(&f->dev, hdr, 4, rx, 2);
    if (r != EDEV_OK) return r;
    if (mfg) *mfg = rx[0];
    if (device_id) *device_id = rx[1];
    return EDEV_OK;
}

int w25q32_read_unique_id(w25q32_t *f, uint8_t id[W25Q32_UNIQUE_ID_LEN]) {
    if (!f || !id) return EDEV_ERR_INVAL;
    uint8_t hdr[5] = { W25Q32_CMD_UNIQUE_ID, 0x00, 0x00, 0x00, 0x00 };
    return edev_spi_dev_xfer(&f->dev, hdr, 5, id, W25Q32_UNIQUE_ID_LEN);
}

int w25q32_read_sfdp(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len) {
    if (!f || !buf || len == 0) return EDEV_ERR_INVAL;
    uint8_t hdr[5] = { W25Q32_CMD_READ_SFDP,
                       (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)addr, 0x00 };
    return edev_spi_dev_xfer(&f->dev, hdr, 5, buf, len);
}

int w25q32_write_enable(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_WRITE_ENABLE;
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

int w25q32_write_disable(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_WRITE_DISABLE;
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

int w25q32_read_status1(w25q32_t *f, uint8_t *status) {
    if (!f || !status) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_READ_SR1;
    return edev_spi_dev_xfer(&f->dev, &cmd, 1, status, 1);
}

int w25q32_read_status2(w25q32_t *f, uint8_t *status) {
    if (!f || !status) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_READ_SR2;
    return edev_spi_dev_xfer(&f->dev, &cmd, 1, status, 1);
}

int w25q32_read_status3(w25q32_t *f, uint8_t *status) {
    if (!f || !status) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_READ_SR3;
    return edev_spi_dev_xfer(&f->dev, &cmd, 1, status, 1);
}

int w25q32_write_status(w25q32_t *f, uint8_t sr1, uint8_t sr2, uint8_t sr3, bool volatile_write) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t en = volatile_write ? W25Q32_CMD_VOLATILE_SR_WRITE_EN : W25Q32_CMD_WRITE_ENABLE;
    int r;

    /* SR1 */
    r = edev_spi_dev_write(&f->dev, &en, 1);
    if (r != EDEV_OK) return r;
    uint8_t buf1[2] = { W25Q32_CMD_WRITE_SR1, sr1 };
    r = edev_spi_dev_write(&f->dev, buf1, 2);
    if (r != EDEV_OK) return r;
    r = w25q32_wait_ready(f, 100);
    if (r != EDEV_OK) return r;

    /* SR2 */
    r = edev_spi_dev_write(&f->dev, &en, 1);
    if (r != EDEV_OK) return r;
    uint8_t buf2[2] = { W25Q32_CMD_WRITE_SR2, sr2 };
    r = edev_spi_dev_write(&f->dev, buf2, 2);
    if (r != EDEV_OK) return r;
    r = w25q32_wait_ready(f, 100);
    if (r != EDEV_OK) return r;

    /* SR3 */
    r = edev_spi_dev_write(&f->dev, &en, 1);
    if (r != EDEV_OK) return r;
    uint8_t buf3[2] = { W25Q32_CMD_WRITE_SR3, sr3 };
    r = edev_spi_dev_write(&f->dev, buf3, 2);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 100);
}

int w25q32_wait_ready(w25q32_t *f, uint32_t timeout_ms) {
    if (!f) return EDEV_ERR_INVAL;
    while (1) {
        uint8_t st = 0;
        int r = w25q32_read_status1(f, &st);
        if (r != EDEV_OK) return r;
        if (!(st & W25Q32_SR1_BUSY)) return EDEV_OK;
        if (timeout_ms == 0) return EDEV_ERR_TIMEOUT;
        edev_delay_ms(1);
        timeout_ms--;
    }
}

int w25q32_read(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len) {
    return read_with_cmd(f, W25Q32_CMD_READ, addr, buf, len, 0);
}

int w25q32_fast_read(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len) {
    return read_with_cmd(f, W25Q32_CMD_FAST_READ, addr, buf, len, 1);
}

int w25q32_page_program(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len) {
    if (!f || !data) return EDEV_ERR_INVAL;
    if (len == 0 || len > W25Q32_PAGE_SIZE) return EDEV_ERR_INVAL;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;
    if ((addr % W25Q32_PAGE_SIZE) + len > W25Q32_PAGE_SIZE) return EDEV_ERR_INVAL;

    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;

    uint8_t hdr[4] = { W25Q32_CMD_PAGE_PROGRAM,
                       (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)addr };
    r = edev_spi_dev_xfer2(&f->dev, hdr, 4, data, len, NULL, 0);
    if (r != EDEV_OK) return r;

    return w25q32_wait_ready(f, 100);
}

int w25q32_write(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len) {
    if (!f || !data) return EDEV_ERR_INVAL;
    if (len == 0) return EDEV_OK;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;

    size_t remaining = len;
    const uint8_t *p = data;
    uint32_t a = addr;
    while (remaining > 0) {
        size_t page_off = a % W25Q32_PAGE_SIZE;
        size_t space = W25Q32_PAGE_SIZE - page_off;
        size_t chunk = remaining < space ? remaining : space;
        if (chunk == 0) chunk = W25Q32_PAGE_SIZE;
        int r = w25q32_page_program(f, a, p, chunk);
        if (r != EDEV_OK) return r;
        a += (uint32_t)chunk;
        p += chunk;
        remaining -= chunk;
    }
    return EDEV_OK;
}

int w25q32_write_verify(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len) {
    if (!f || !data) return EDEV_ERR_INVAL;
    int r = w25q32_write(f, addr, data, len);
    if (r != EDEV_OK) return r;
    /* Read back and compare. */
    uint8_t *buf = (uint8_t *)data; /* reuse? need separate; allocate small? */
    /* Use a stack-ish temporary for modest lengths; fall back to chunked compare. */
    size_t pos = 0;
    while (pos < len) {
        size_t chunk = len - pos;
        if (chunk > 256) chunk = 256;
        uint8_t tmp[256];
        r = w25q32_read(f, addr + (uint32_t)pos, tmp, chunk);
        if (r != EDEV_OK) return r;
        if (memcmp(tmp, data + pos, chunk) != 0) return EDEV_ERR_IO;
        pos += chunk;
    }
    (void)buf;
    return EDEV_OK;
}

int w25q32_erase_sector(w25q32_t *f, uint32_t addr) {
    if (!f) return EDEV_ERR_INVAL;
    if (addr % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (addr >= f->capacity) return EDEV_ERR_INVAL;

    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    r = cmd_addr(f, W25Q32_CMD_SECTOR_ERASE_4K, addr);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 1000);
}

int w25q32_erase_block32(w25q32_t *f, uint32_t addr) {
    if (!f) return EDEV_ERR_INVAL;
    if (addr % W25Q32_BLOCK32_SIZE != 0) return EDEV_ERR_INVAL;
    if (addr >= f->capacity) return EDEV_ERR_INVAL;

    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    r = cmd_addr(f, W25Q32_CMD_BLOCK_ERASE_32K, addr);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 2000);
}

int w25q32_erase_block64(w25q32_t *f, uint32_t addr) {
    if (!f) return EDEV_ERR_INVAL;
    if (addr % W25Q32_BLOCK64_SIZE != 0) return EDEV_ERR_INVAL;
    if (addr >= f->capacity) return EDEV_ERR_INVAL;

    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    r = cmd_addr(f, W25Q32_CMD_BLOCK_ERASE_64K, addr);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 3000);
}

int w25q32_erase_chip(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    uint8_t cmd = W25Q32_CMD_CHIP_ERASE_1;
    r = edev_spi_dev_write(&f->dev, &cmd, 1);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 120000);
}

int w25q32_erase_range(w25q32_t *f, uint32_t addr, size_t len) {
    if (!f) return EDEV_ERR_INVAL;
    if (len == 0) return EDEV_OK;
    if (addr % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;

    uint32_t end = addr + (uint32_t)len;
    /* Round end up to sector boundary so the last partial sector is erased. */
    if (end % W25Q32_SECTOR_SIZE != 0)
        end += W25Q32_SECTOR_SIZE - (end % W25Q32_SECTOR_SIZE);

    uint32_t a = addr;
    while (a < end) {
        uint32_t remaining = end - a;
        int r;
        if (remaining >= W25Q32_BLOCK64_SIZE && (a % W25Q32_BLOCK64_SIZE == 0)) {
            r = w25q32_erase_block64(f, a);
            a += W25Q32_BLOCK64_SIZE;
        } else if (remaining >= W25Q32_BLOCK32_SIZE && (a % W25Q32_BLOCK32_SIZE == 0)) {
            r = w25q32_erase_block32(f, a);
            a += W25Q32_BLOCK32_SIZE;
        } else {
            r = w25q32_erase_sector(f, a);
            a += W25Q32_SECTOR_SIZE;
        }
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

int w25q32_suspend(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_ERASE_PROGRAM_SUSPEND;
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

int w25q32_resume(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_ERASE_PROGRAM_RESUME;
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

int w25q32_power_down(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_POWER_DOWN;
    return edev_spi_dev_write(&f->dev, &cmd, 1);
}

int w25q32_wake(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t cmd = W25Q32_CMD_RELEASE_POWER_DOWN;
    int r = edev_spi_dev_write(&f->dev, &cmd, 1);
    if (r != EDEV_OK) return r;
    edev_delay_ms(1);
    return EDEV_OK;
}

int w25q32_software_reset(w25q32_t *f) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t en = W25Q32_CMD_ENABLE_RESET;
    int r = edev_spi_dev_write(&f->dev, &en, 1);
    if (r != EDEV_OK) return r;
    uint8_t rst = W25Q32_CMD_RESET;
    r = edev_spi_dev_write(&f->dev, &rst, 1);
    if (r != EDEV_OK) return r;
    edev_delay_ms(1);
    return EDEV_OK;
}

int w25q32_set_block_protect(w25q32_t *f, uint8_t bp, bool tb, bool sec, bool cmp) {
    if (!f) return EDEV_ERR_INVAL;
    uint8_t sr1 = (uint8_t)((bp & 0x07u) << 2);
    if (tb) sr1 |= W25Q32_SR1_TB;
    if (sec) sr1 |= W25Q32_SR1_SEC;
    /* SRL/SRP not touched here */
    uint8_t sr2 = 0;
    if (cmp) sr2 |= W25Q32_SR2_CMP;
    return w25q32_write_status(f, sr1, sr2, 0, false);
}

int w25q32_lock_status_register(w25q32_t *f, bool lock) {
    if (!f) return EDEV_ERR_INVAL;
    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    uint8_t buf[3] = { W25Q32_CMD_WRITE_SR1,
                        lock ? W25Q32_SR1_SRP : 0,
                        lock ? W25Q32_SR2_SRL : 0 };
    r = edev_spi_dev_write(&f->dev, buf, sizeof(buf));
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 100);
}

static uint32_t security_addr(w25q32_t *f, uint8_t reg, uint32_t addr) {
    (void)f;
    return security_base(reg) + (addr & 0x0FFu);
}

int w25q32_read_security_register(w25q32_t *f, uint8_t reg, uint32_t addr, uint8_t *buf, size_t len) {
    if (!f || !buf || len == 0 || reg < 1 || reg > 3) return EDEV_ERR_INVAL;
    uint32_t a = security_addr(f, reg, addr);
    return read_with_cmd(f, W25Q32_CMD_READ_SECURITY_REG, a, buf, len, 1);
}

int w25q32_program_security_register(w25q32_t *f, uint8_t reg, uint32_t addr, const uint8_t *data, size_t len) {
    if (!f || !data || len == 0 || reg < 1 || reg > 3) return EDEV_ERR_INVAL;
    if (len > W25Q32_PAGE_SIZE) return EDEV_ERR_INVAL;
    uint32_t a = security_addr(f, reg, addr);
    if (a + len > security_base(reg) + 256u) return EDEV_ERR_INVAL;

    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    uint8_t hdr[4] = { W25Q32_CMD_PROGRAM_SECURITY_REG,
                       (uint8_t)(a >> 16), (uint8_t)(a >> 8), (uint8_t)a };
    r = edev_spi_dev_xfer2(&f->dev, hdr, 4, data, len, NULL, 0);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 100);
}

int w25q32_erase_security_register(w25q32_t *f, uint8_t reg, uint32_t addr) {
    if (!f || reg < 1 || reg > 3) return EDEV_ERR_INVAL;
    uint32_t a = security_base(reg) + (addr & ~0xFFu); /* sector within security reg */
    (void)a;
    int r = w25q32_write_enable(f);
    if (r != EDEV_OK) return r;
    uint8_t buf[4] = { W25Q32_CMD_ERASE_SECURITY_REG,
                       (uint8_t)(security_base(reg) >> 16),
                       (uint8_t)(security_base(reg) >> 8),
                       0x00 };
    r = edev_spi_dev_write(&f->dev, buf, 4);
    if (r != EDEV_OK) return r;
    return w25q32_wait_ready(f, 100);
}

int w25q32_is_erased(w25q32_t *f, uint32_t addr, size_t len) {
    if (!f) return EDEV_ERR_INVAL;
    if (len == 0) return EDEV_OK;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;

    size_t pos = 0;
    while (pos < len) {
        size_t chunk = len - pos;
        if (chunk > 256) chunk = 256;
        uint8_t tmp[256];
        int r = w25q32_read(f, addr + (uint32_t)pos, tmp, chunk);
        if (r != EDEV_OK) return r;
        for (size_t i = 0; i < chunk; i++) {
            if (tmp[i] != 0xFF) return EDEV_ERR_IO; /* not erased */
        }
        pos += chunk;
    }
    return EDEV_OK;
}

int w25q32_update(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len, uint8_t *scratch_4096) {
    if (!f || !data || !scratch_4096) return EDEV_ERR_INVAL;
    if (len == 0) return EDEV_OK;
    if (addr + len > f->capacity) return EDEV_ERR_INVAL;

    uint32_t cur = addr & ~(W25Q32_SECTOR_SIZE - 1u);
    uint32_t end = addr + (uint32_t)len;
    while (cur < end) {
        /* Read current sector. */
        int r = w25q32_read(f, cur, scratch_4096, W25Q32_SECTOR_SIZE);
        if (r != EDEV_OK) return r;

        /* Apply updates overlapping this sector. */
        uint32_t sec_start = cur;
        uint32_t sec_end = cur + W25Q32_SECTOR_SIZE;
        uint32_t upd_s = addr > sec_start ? addr : sec_start;
        uint32_t upd_e = end < sec_end ? end : sec_end;
        if (upd_s < upd_e) {
            size_t off = upd_s - sec_start;
            size_t n = upd_e - upd_s;
            memcpy(scratch_4096 + off, data + (upd_s - addr), n);
        }

        /* Erase and rewrite. */
        r = w25q32_erase_sector(f, cur);
        if (r != EDEV_OK) return r;
        r = w25q32_write(f, cur, scratch_4096, W25Q32_SECTOR_SIZE);
        if (r != EDEV_OK) return r;

        cur += W25Q32_SECTOR_SIZE;
    }
    return EDEV_OK;
}

int w25q32_kv_set(w25q32_t *f, uint32_t base, const char *key,
                   const void *value, size_t len, uint8_t *scratch_4096) {
    if (!f || !key || !value || !scratch_4096) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    size_t kl = strlen(key);
    if (kl == 0 || kl > 255) return EDEV_ERR_INVAL;
    if (len > 65535) return EDEV_ERR_INVAL;

    int r = w25q32_read(f, base, scratch_4096, W25Q32_SECTOR_SIZE);
    if (r != EDEV_OK) return r;

    /* Rebuild in place: drop the matching key. */
    size_t ooff = 0;
    size_t off = 0;
    while (off + 3 <= W25Q32_SECTOR_SIZE && scratch_4096[off] != 0xFF) {
        uint8_t rkl = scratch_4096[off];
        if (rkl == 0) break;
        uint16_t rvl = (uint16_t)scratch_4096[off + 1] | ((uint16_t)scratch_4096[off + 2] << 8);
        if (off + 3 + rkl + rvl > W25Q32_SECTOR_SIZE) break;
        int same = (strlen(key) == rkl) && (memcmp(scratch_4096 + off + 3, key, rkl) == 0);
        if (!same) {
            if (ooff + 3 + rkl + rvl > W25Q32_SECTOR_SIZE) break;
            if (ooff != off) memmove(scratch_4096 + ooff, scratch_4096 + off, 3 + rkl + rvl);
            ooff += 3 + rkl + rvl;
        }
        off += 3 + rkl + rvl;
    }
    memset(scratch_4096 + ooff, 0xFF, W25Q32_SECTOR_SIZE - ooff);

    /* Append new record. */
    size_t need = 3 + kl + len;
    if (ooff + need > W25Q32_SECTOR_SIZE) return EDEV_ERR_INVAL;
    scratch_4096[ooff] = (uint8_t)kl;
    scratch_4096[ooff + 1] = (uint8_t)(len & 0xFF);
    scratch_4096[ooff + 2] = (uint8_t)((len >> 8) & 0xFF);
    memcpy(scratch_4096 + ooff + 3, key, kl);
    memcpy(scratch_4096 + ooff + 3 + kl, value, len);
    ooff += need;
    memset(scratch_4096 + ooff, 0xFF, W25Q32_SECTOR_SIZE - ooff);

    r = w25q32_erase_sector(f, base);
    if (r != EDEV_OK) return r;
    return w25q32_write(f, base, scratch_4096, W25Q32_SECTOR_SIZE);
}

int w25q32_kv_get(w25q32_t *f, uint32_t base, const char *key,
                   void *value, size_t *len) {
    if (!f || !key || !len) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    uint8_t sec[W25Q32_SECTOR_SIZE];
    int r = w25q32_read(f, base, sec, W25Q32_SECTOR_SIZE);
    if (r != EDEV_OK) return r;

    size_t off = 0;
    while (off + 3 <= W25Q32_SECTOR_SIZE && sec[off] != 0xFF) {
        uint8_t kl = sec[off];
        if (kl == 0) break;
        uint16_t vl = (uint16_t)sec[off + 1] | ((uint16_t)sec[off + 2] << 8);
        if (off + 3 + kl + vl > W25Q32_SECTOR_SIZE) break;
        if (strlen(key) == kl && memcmp(sec + off + 3, key, kl) == 0) {
            if (value && *len >= vl) {
                memcpy(value, sec + off + 3 + kl, vl);
            } else if (value) {
                *len = vl;
                return EDEV_ERR_INVAL;
            }
            *len = vl;
            return EDEV_OK;
        }
        off += 3 + kl + vl;
    }
    return EDEV_ERR_NACK; /* not found */
}

int w25q32_kv_delete(w25q32_t *f, uint32_t base, const char *key,
                     uint8_t *scratch_4096) {
    if (!f || !key || !scratch_4096) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    int r = w25q32_read(f, base, scratch_4096, W25Q32_SECTOR_SIZE);
    if (r != EDEV_OK) return r;

    size_t ooff = 0;
    size_t off = 0;
    int found = 0;
    while (off + 3 <= W25Q32_SECTOR_SIZE && scratch_4096[off] != 0xFF) {
        uint8_t rkl = scratch_4096[off];
        if (rkl == 0) break;
        uint16_t rvl = (uint16_t)scratch_4096[off + 1] | ((uint16_t)scratch_4096[off + 2] << 8);
        if (off + 3 + rkl + rvl > W25Q32_SECTOR_SIZE) break;
        int same = (strlen(key) == rkl) && (memcmp(scratch_4096 + off + 3, key, rkl) == 0);
        if (same) found = 1;
        else {
            if (ooff + 3 + rkl + rvl > W25Q32_SECTOR_SIZE) break;
            if (ooff != off) memmove(scratch_4096 + ooff, scratch_4096 + off, 3 + rkl + rvl);
            ooff += 3 + rkl + rvl;
        }
        off += 3 + rkl + rvl;
    }
    if (!found) return EDEV_ERR_NACK;
    memset(scratch_4096 + ooff, 0xFF, W25Q32_SECTOR_SIZE - ooff);

    r = w25q32_erase_sector(f, base);
    if (r != EDEV_OK) return r;
    return w25q32_write(f, base, scratch_4096, W25Q32_SECTOR_SIZE);
}

/* ---- Log ring helpers ---- */
static int log_find_append(w25q32_t *f, uint32_t base, size_t nsec,
                           uint32_t *sec_out, size_t *off_out) {
    for (size_t s = 0; s < nsec; s++) {
        uint32_t sbase = base + (uint32_t)s * W25Q32_SECTOR_SIZE;
        size_t off = 0;
        while (off + 2 <= W25Q32_SECTOR_SIZE) {
            uint8_t hdr[2];
            int r = w25q32_read(f, sbase + (uint32_t)off, hdr, 2);
            if (r != EDEV_OK) return r;
            if (hdr[0] == 0xFF && hdr[1] == 0xFF) {
                *sec_out = (uint32_t)s;
                *off_out = off;
                return EDEV_OK;
            }
            uint16_t len = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
            if (len == 0 || len > W25Q32_SECTOR_SIZE - 2 || off + 2 + len > W25Q32_SECTOR_SIZE) break;
            off += 2 + len;
        }
    }
    /* All sectors full: erase sector 0 and wrap. */
    int r = w25q32_erase_sector(f, base);
    if (r != EDEV_OK) return r;
    *sec_out = 0;
    *off_out = 0;
    return EDEV_OK;
}

int w25q32_log_append(w25q32_t *f, uint32_t base, size_t size,
                      const void *data, size_t len) {
    if (!f || !data || len == 0 || len > W25Q32_SECTOR_SIZE - 2) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (size < 2 * W25Q32_SECTOR_SIZE || size % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    size_t nsec = size / W25Q32_SECTOR_SIZE;
    uint32_t sec = 0;
    size_t off = 0;
    int r = log_find_append(f, base, nsec, &sec, &off);
    if (r != EDEV_OK) return r;

    if (off + 2 + len > W25Q32_SECTOR_SIZE) {
        uint32_t next = (sec + 1) % (uint32_t)nsec;
        r = w25q32_erase_sector(f, base + next * W25Q32_SECTOR_SIZE);
        if (r != EDEV_OK) return r;
        sec = next;
        off = 0;
    }

    uint32_t addr = base + sec * W25Q32_SECTOR_SIZE + (uint32_t)off;
    uint8_t hdr[2] = { (uint8_t)(len & 0xFF), (uint8_t)((len >> 8) & 0xFF) };
    r = w25q32_write(f, addr, hdr, 2);
    if (r != EDEV_OK) return r;
    return w25q32_write(f, addr + 2, data, len);
}

int w25q32_log_count(w25q32_t *f, uint32_t base, size_t size, size_t *count) {
    if (!f || !count) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (size < 2 * W25Q32_SECTOR_SIZE || size % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    size_t nsec = size / W25Q32_SECTOR_SIZE;
    size_t total = 0;
    for (size_t s = 0; s < nsec; s++) {
        uint32_t sbase = base + (uint32_t)s * W25Q32_SECTOR_SIZE;
        size_t off = 0;
        while (off + 2 <= W25Q32_SECTOR_SIZE) {
            uint8_t hdr[2];
            int r = w25q32_read(f, sbase + (uint32_t)off, hdr, 2);
            if (r != EDEV_OK) return r;
            if (hdr[0] == 0xFF && hdr[1] == 0xFF) break;
            uint16_t len = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
            if (len == 0 || len > W25Q32_SECTOR_SIZE - 2 || off + 2 + len > W25Q32_SECTOR_SIZE) break;
            total++;
            off += 2 + len;
        }
    }
    *count = total;
    return EDEV_OK;
}

int w25q32_log_read(w25q32_t *f, uint32_t base, size_t size, size_t index,
                    void *buf, size_t *len) {
    if (!f || !buf || !len) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (size < 2 * W25Q32_SECTOR_SIZE || size % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    size_t nsec = size / W25Q32_SECTOR_SIZE;
    size_t idx = 0;
    for (size_t s = 0; s < nsec; s++) {
        uint32_t sbase = base + (uint32_t)s * W25Q32_SECTOR_SIZE;
        size_t off = 0;
        while (off + 2 <= W25Q32_SECTOR_SIZE) {
            uint8_t hdr[2];
            int r = w25q32_read(f, sbase + (uint32_t)off, hdr, 2);
            if (r != EDEV_OK) return r;
            if (hdr[0] == 0xFF && hdr[1] == 0xFF) break;
            uint16_t rlen = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
            if (rlen == 0 || rlen > W25Q32_SECTOR_SIZE - 2 || off + 2 + rlen > W25Q32_SECTOR_SIZE) break;
            if (idx == index) {
                if (*len < rlen) { *len = rlen; return EDEV_ERR_INVAL; }
                r = w25q32_read(f, sbase + (uint32_t)off + 2, buf, rlen);
                if (r != EDEV_OK) return r;
                *len = rlen;
                return EDEV_OK;
            }
            idx++;
            off += 2 + rlen;
        }
    }
    return EDEV_ERR_NACK;
}

int w25q32_log_clear(w25q32_t *f, uint32_t base, size_t size) {
    if (!f) return EDEV_ERR_INVAL;
    if (base % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;
    if (size < 2 * W25Q32_SECTOR_SIZE || size % W25Q32_SECTOR_SIZE != 0) return EDEV_ERR_INVAL;

    size_t nsec = size / W25Q32_SECTOR_SIZE;
    for (size_t s = 0; s < nsec; s++) {
        int r = w25q32_erase_sector(f, base + (uint32_t)s * W25Q32_SECTOR_SIZE);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}