#ifndef EDEV_W25Q32_H
#define EDEV_W25Q32_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "edev/edev_errors.h"
#include "edev/bus/bus_spi.h"
#include "edev/bus/spi_dev.h"
#include "edev/drivers/storage/w25q32_regs.h"

/* Caller-owned. No hidden globals. */
typedef struct {
    edev_spi_dev_t dev;
    uint32_t       capacity;
    uint8_t        jedec[3];
} w25q32_t;

/* Init: wake, read JEDEC, require manufacturer 0xEF, record capacity. */
int w25q32_init(w25q32_t *f, edev_spi_bus_t *bus, uint8_t cs);

/* Identification */
int w25q32_read_jedec(w25q32_t *f, uint8_t *mfg, uint8_t *type, uint8_t *capacity);
int w25q32_read_mfg_device_id(w25q32_t *f, uint8_t *mfg, uint8_t *device_id);
int w25q32_read_unique_id(w25q32_t *f, uint8_t id[W25Q32_UNIQUE_ID_LEN]);
int w25q32_read_sfdp(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len);

/* Status / control */
int w25q32_write_enable(w25q32_t *f);
int w25q32_write_disable(w25q32_t *f);
int w25q32_read_status1(w25q32_t *f, uint8_t *status);
int w25q32_read_status2(w25q32_t *f, uint8_t *status);
int w25q32_read_status3(w25q32_t *f, uint8_t *status);
int w25q32_write_status(w25q32_t *f, uint8_t sr1, uint8_t sr2, uint8_t sr3, bool volatile_write);
int w25q32_wait_ready(w25q32_t *f, uint32_t timeout_ms);

/* Data */
int w25q32_read(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len);
int w25q32_fast_read(w25q32_t *f, uint32_t addr, uint8_t *buf, size_t len);
int w25q32_page_program(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len);
int w25q32_write(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len);
int w25q32_write_verify(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len);

/* Erase */
int w25q32_erase_sector(w25q32_t *f, uint32_t addr);
int w25q32_erase_block32(w25q32_t *f, uint32_t addr);
int w25q32_erase_block64(w25q32_t *f, uint32_t addr);
int w25q32_erase_chip(w25q32_t *f);
int w25q32_erase_range(w25q32_t *f, uint32_t addr, size_t len);

/* Suspend / resume */
int w25q32_suspend(w25q32_t *f);
int w25q32_resume(w25q32_t *f);

/* Power */
int w25q32_power_down(w25q32_t *f);
int w25q32_wake(w25q32_t *f);

/* Reset */
int w25q32_software_reset(w25q32_t *f);

/* Protection */
int w25q32_set_block_protect(w25q32_t *f, uint8_t bp, bool tb, bool sec, bool cmp);
int w25q32_lock_status_register(w25q32_t *f, bool lock);

/* Security registers (1..3) */
int w25q32_read_security_register(w25q32_t *f, uint8_t reg, uint32_t addr, uint8_t *buf, size_t len);
int w25q32_program_security_register(w25q32_t *f, uint8_t reg, uint32_t addr, const uint8_t *data, size_t len);
int w25q32_erase_security_register(w25q32_t *f, uint8_t reg, uint32_t addr);

/* Helpers */
int w25q32_is_erased(w25q32_t *f, uint32_t addr, size_t len);
int w25q32_update(w25q32_t *f, uint32_t addr, const uint8_t *data, size_t len, uint8_t *scratch_4096);

/* ---- Simple sector-backed key/value store (one 4 KB sector) ----
   Records are [key_len:u8][val_len:u16 LE][key][value]. A 0xFF key_len marks
   the end of used space. The caller supplies a 4096-byte scratch buffer for
   set/delete (which rewrite the whole sector). */
int w25q32_kv_set(w25q32_t *f, uint32_t base, const char *key,
                   const void *value, size_t len, uint8_t *scratch_4096);
int w25q32_kv_get(w25q32_t *f, uint32_t base, const char *key,
                   void *value, size_t *len);
int w25q32_kv_delete(w25q32_t *f, uint32_t base, const char *key,
                     uint8_t *scratch_4096);

/* ---- Simple append-only flash log (ring of 4 KB sectors) ----
   base/size must be sector-aligned; size >= 2 sectors. Records are
   [len:u16 LE][data]. When a sector fills, the next sector is erased and
   used; when the whole region fills, sector 0 is erased and logging wraps. */
int w25q32_log_append(w25q32_t *f, uint32_t base, size_t size,
                      const void *data, size_t len);
int w25q32_log_count(w25q32_t *f, uint32_t base, size_t size, size_t *count);
int w25q32_log_read(w25q32_t *f, uint32_t base, size_t size, size_t index,
                    void *buf, size_t *len);
int w25q32_log_clear(w25q32_t *f, uint32_t base, size_t size);

#endif /* EDEV_W25Q32_H */