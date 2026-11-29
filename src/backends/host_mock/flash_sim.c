#include "edev/backends/host_mock/flash_sim.h"
#include "edev/drivers/storage/w25q32_regs.h"
#include <string.h>

static bool cmd_needs_address(uint8_t cmd) {
    switch (cmd) {
        case W25Q32_CMD_READ:
        case W25Q32_CMD_FAST_READ:
        case W25Q32_CMD_PAGE_PROGRAM:
        case W25Q32_CMD_SECTOR_ERASE_4K:
        case W25Q32_CMD_BLOCK_ERASE_32K:
        case W25Q32_CMD_BLOCK_ERASE_64K:
        case W25Q32_CMD_READ_SECURITY_REG:
        case W25Q32_CMD_PROGRAM_SECURITY_REG:
        case W25Q32_CMD_ERASE_SECURITY_REG:
        case W25Q32_CMD_READ_SFDP:
            return true;
        default:
            return false;
    }
}

static int cmd_addr_bytes(uint8_t cmd) {
    if (cmd == W25Q32_CMD_UNIQUE_ID) return 4;          /* 4 dummy bytes */
    if (cmd == W25Q32_CMD_READ_SFDP) return 4;           /* 3 addr + 1 dummy */
    if (cmd == W25Q32_CMD_RELEASE_POWER_DOWN) return 3;  /* 3 dummy bytes */
    if (cmd == W25Q32_CMD_MFG_DEVICE_ID) return 3;       /* 3 addr bytes */
    return 3;
}

static void process_write_byte(flash_sim_t *s, uint8_t b) {
    if (s->phase == 0) {
        s->cmd = b;
        s->phase = 1;
        s->addr = 0;
        s->addr_bytes = 0;
        s->read_ptr = 0;
        s->id_idx = 0;
        s->dirty = false;

        switch (b) {
            case W25Q32_CMD_WRITE_ENABLE:
            case W25Q32_CMD_VOLATILE_SR_WRITE_EN:
                if (s->busy_polls == 0) s->wel = true;
                break;
            case W25Q32_CMD_WRITE_DISABLE:
                s->wel = false;
                break;
            case W25Q32_CMD_CHIP_ERASE_1:
            case W25Q32_CMD_CHIP_ERASE_2:
                /* address phase not used; execute immediately if WEL */
                if (s->wel && s->busy_polls == 0) {
                    memset(s->mem, 0xFF, FLASH_SIM_CAPACITY);
                    s->wel = false;
                    s->dirty = true;
                }
                break;
            case W25Q32_CMD_POWER_DOWN:
                s->powered_down = true;
                break;
            case W25Q32_CMD_RELEASE_POWER_DOWN:
                s->powered_down = false;
                break;
            case W25Q32_CMD_ENABLE_RESET:
                break;
            case W25Q32_CMD_RESET:
                s->status1 = 0; s->status2 = 0; s->status3 = 0;
                s->wel = false; s->busy_polls = 0; s->powered_down = false;
                break;
            default:
                break;
        }
        return;
    }

    if (cmd_needs_address(s->cmd) && s->addr_bytes < cmd_addr_bytes(s->cmd)) {
        s->addr = (s->addr << 8) | b;
        s->addr_bytes++;
        if (s->addr_bytes == cmd_addr_bytes(s->cmd)) {
            s->phase = 2;
            s->read_ptr = s->addr;
            /* Execute erase commands once address is complete. */
            switch (s->cmd) {
                case W25Q32_CMD_SECTOR_ERASE_4K:
                    if (s->wel && s->busy_polls == 0) {
                        uint32_t base = s->addr & ~(W25Q32_SECTOR_SIZE - 1u);
                        memset(s->mem + base, 0xFF, W25Q32_SECTOR_SIZE);
                        s->wel = false; s->dirty = true;
                    }
                    break;
                case W25Q32_CMD_BLOCK_ERASE_32K:
                    if (s->wel && s->busy_polls == 0) {
                        uint32_t base = s->addr & ~(W25Q32_BLOCK32_SIZE - 1u);
                        memset(s->mem + base, 0xFF, W25Q32_BLOCK32_SIZE);
                        s->wel = false; s->dirty = true;
                    }
                    break;
                case W25Q32_CMD_BLOCK_ERASE_64K:
                    if (s->wel && s->busy_polls == 0) {
                        uint32_t base = s->addr & ~(W25Q32_BLOCK64_SIZE - 1u);
                        memset(s->mem + base, 0xFF, W25Q32_BLOCK64_SIZE);
                        s->wel = false; s->dirty = true;
                    }
                    break;
                case W25Q32_CMD_ERASE_SECURITY_REG:
                    if (s->wel && s->busy_polls == 0) {
                        uint32_t base = (s->addr & 0xF000u); /* sector within security region */
                        memset(s->mem + base, 0xFF, W25Q32_SECTOR_SIZE);
                        s->wel = false; s->dirty = true;
                    }
                    break;
                default:
                    break;
            }
        }
        return;
    }

    /* Data phase. */
    switch (s->cmd) {
        case W25Q32_CMD_PAGE_PROGRAM: {
            if (!s->wel || s->busy_polls != 0) break;
            uint32_t page_base = s->addr & ~(W25Q32_PAGE_SIZE - 1u);
            uint32_t off = (s->addr + s->read_ptr) % W25Q32_PAGE_SIZE; /* data index */
            /* Use a data counter: read_ptr was set to addr; track separately via addr_bytes? */
            uint32_t idx = page_base + ((s->addr + (uint32_t)s->id_idx) % W25Q32_PAGE_SIZE);
            if (idx < FLASH_SIM_CAPACITY) s->mem[idx] &= b;
            s->id_idx++;
            s->dirty = true;
            break;
        }
        case W25Q32_CMD_PROGRAM_SECURITY_REG: {
            if (!s->wel || s->busy_polls != 0) break;
            uint32_t idx = s->addr + s->id_idx;
            if (idx < FLASH_SIM_CAPACITY) s->mem[idx] &= b;
            s->id_idx++;
            s->dirty = true;
            break;
        }
        case W25Q32_CMD_WRITE_SR1:
            if (s->id_idx == 0) s->status1 = b;
            else if (s->id_idx == 1) s->status2 = b;
            s->id_idx++;
            break;
        case W25Q32_CMD_WRITE_SR2:
            s->status2 = b;
            break;
        case W25Q32_CMD_WRITE_SR3:
            s->status3 = b;
            break;
        default:
            break;
    }
}

static uint8_t read_byte(flash_sim_t *s) {
    if (s->powered_down) return 0xFF;

    /* BUSY bit reflects remaining polls. */
    uint8_t st1 = s->status1;
    if (s->busy_polls > 0) st1 |= W25Q32_SR1_BUSY;
    else st1 &= (uint8_t)~W25Q32_SR1_BUSY;

    switch (s->cmd) {
        case W25Q32_CMD_READ_SR1:
            if (s->busy_polls > 0) s->busy_polls--;
            return st1;
        case W25Q32_CMD_READ_SR2:
            return s->status2;
        case W25Q32_CMD_READ_SR3:
            return s->status3;
        case W25Q32_CMD_JEDEC_ID: {
            static const uint8_t jedec[3] = { W25Q32_JEDEC_MFG, W25Q32_JEDEC_TYPE, W25Q32_JEDEC_CAP_32 };
            if (s->id_idx < 3) return jedec[s->id_idx++];
            return 0xFF;
        }
        case W25Q32_CMD_MFG_DEVICE_ID: {
            /* mfg then device id */
            if (s->id_idx == 0) { s->id_idx++; return W25Q32_JEDEC_MFG; }
            if (s->id_idx == 1) { s->id_idx++; return 0x15; }
            return 0xFF;
        }
        case W25Q32_CMD_UNIQUE_ID: {
            if (s->id_idx < (int)W25Q32_UNIQUE_ID_LEN) {
                uint8_t v = (uint8_t)(s->unique_id >> (56 - s->id_idx * 8));
                s->id_idx++;
                return v;
            }
            return 0xFF;
        }
        case W25Q32_CMD_RELEASE_POWER_DOWN: {
            /* device id after 3 dummy bytes; return 0x15 */
            if (s->id_idx < 3) { s->id_idx++; return 0xFF; }
            if (s->id_idx == 3) { s->id_idx++; return 0x15; }
            return 0xFF;
        }
        case W25Q32_CMD_READ:
        case W25Q32_CMD_FAST_READ:
        case W25Q32_CMD_READ_SECURITY_REG: {
            if (s->read_ptr >= FLASH_SIM_CAPACITY) return 0xFF;
            uint8_t v = s->mem[s->read_ptr % FLASH_SIM_CAPACITY];
            s->read_ptr++;
            return v;
        }
        case W25Q32_CMD_READ_SFDP: {
            /* return 0xFF for simplicity */
            return 0xFF;
        }
        default:
            return 0xFF;
    }
}

static int mock_write(edev_spi_bus_t *bus, const uint8_t *buf, size_t len) {
    flash_sim_t *s = bus->ctx;
    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }
    if (!s->cs_active) return EDEV_ERR_IO;
    for (size_t i = 0; i < len; i++) process_write_byte(s, buf[i]);
    return EDEV_OK;
}

static int mock_read(edev_spi_bus_t *bus, uint8_t *buf, size_t len) {
    flash_sim_t *s = bus->ctx;
    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }
    if (!s->cs_active) return EDEV_ERR_IO;
    for (size_t i = 0; i < len; i++) buf[i] = read_byte(s);
    return EDEV_OK;
}

static int mock_transfer(edev_spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, size_t len) {
    flash_sim_t *s = bus->ctx;
    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }
    if (!s->cs_active) return EDEV_ERR_IO;
    for (size_t i = 0; i < len; i++) {
        uint8_t b = tx ? tx[i] : 0xFF;
        process_write_byte(s, b);
        if (rx) rx[i] = read_byte(s);
    }
    return EDEV_OK;
}

static int mock_select(edev_spi_bus_t *bus, uint8_t cs, bool active) {
    (void)cs;
    flash_sim_t *s = bus->ctx;
    if (active) {
        s->cs_active = true;
        s->phase = 0;
        s->addr = 0;
        s->addr_bytes = 0;
        s->read_ptr = 0;
        s->id_idx = 0;
        s->dirty = false;
    } else {
        if (s->dirty) {
            s->busy_polls = 5;
            s->wel = false;
        }
        s->cs_active = false;
    }
    return EDEV_OK;
}

static const edev_spi_ops_t sim_ops = {
    .write = mock_write,
    .read = mock_read,
    .transfer = mock_transfer,
    .select = mock_select,
};

void flash_sim_init(edev_spi_bus_t *bus, flash_sim_t *ctx) {
    memset(ctx, 0, sizeof *ctx);
    memset(ctx->mem, 0xFF, FLASH_SIM_CAPACITY);
    ctx->status1 = 0;
    ctx->status2 = 0;
    ctx->status3 = 0;
    ctx->unique_id = 0x123456789ABCDEF0ULL;
    ctx->cs_active = false;
    bus->ops = &sim_ops;
    bus->ctx = ctx;
}