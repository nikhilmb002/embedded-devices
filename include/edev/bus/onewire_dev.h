#ifndef EDEV_ONEWIRE_DEV_H
#define EDEV_ONEWIRE_DEV_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/bus/bus_onewire.h"

#define EDEV_ONEWIRE_ROM_LEN 8

/*
 * A device on a 1-Wire bus: which bus and which 64-bit ROM address.
 * Pass rom = NULL for a single-device bus; commands then use SKIP ROM.
 * On a multi-drop bus every device needs its ROM (see edev_onewire_search).
 */
typedef struct {
    edev_onewire_bus_t *bus;
    uint8_t             rom[EDEV_ONEWIRE_ROM_LEN];
    bool                rom_valid;
} edev_onewire_dev_t;

void edev_onewire_dev_init(edev_onewire_dev_t *dev, edev_onewire_bus_t *bus,
                           const uint8_t *rom);

/* Byte helpers: 1-Wire sends the least-significant bit first. */
int edev_onewire_write_byte(edev_onewire_dev_t *dev, uint8_t value);
int edev_onewire_read_byte(edev_onewire_dev_t *dev, uint8_t *value);

/* Reset + READ ROM. Checks the CRC and stores the ROM in dev on success. */
int edev_onewire_read_rom(edev_onewire_dev_t *dev, uint8_t rom[8]);

/* Reset + MATCH ROM (or SKIP ROM when no ROM was supplied). */
int edev_onewire_select(edev_onewire_dev_t *dev);
int edev_onewire_skip_rom(edev_onewire_dev_t *dev);

/* Dallas/Maxim CRC-8 (polynomial x^8 + x^5 + x^4 + 1, reflected). */
uint8_t edev_onewire_crc8(const uint8_t *data, size_t len);

/* ROM search state. Start with edev_onewire_search_init(). */
typedef struct {
    uint8_t rom[EDEV_ONEWIRE_ROM_LEN];
    int     last_discrepancy;
    int     last_device;
    bool    started;
} edev_onewire_search_t;

void edev_onewire_search_init(edev_onewire_search_t *s);

/* Find the next device. Returns EDEV_OK and fills rom, or EDEV_ERR_NACK when
   there are no more devices. Call again with the same state to continue. */
int edev_onewire_search(edev_onewire_bus_t *bus, edev_onewire_search_t *s,
                        uint8_t rom[8]);

#endif /* EDEV_ONEWIRE_DEV_H */
