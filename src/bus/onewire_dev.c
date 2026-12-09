#include "edev/bus/onewire_dev.h"
#include <string.h>

#define ONEWIRE_CMD_READ_ROM   0x33
#define ONEWIRE_CMD_MATCH_ROM  0x55
#define ONEWIRE_CMD_SKIP_ROM   0xCC
#define ONEWIRE_CMD_SEARCH_ROM 0xF0

static int wire_write_byte(edev_onewire_bus_t *bus, uint8_t value) {
    for (int i = 0; i < 8; i++) {
        int r = edev_onewire_write_bit(bus, (value >> i) & 1u);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

static int wire_read_byte(edev_onewire_bus_t *bus, uint8_t *value) {
    uint8_t v = 0;
    for (int i = 0; i < 8; i++) {
        bool bit = false;
        int r = edev_onewire_read_bit(bus, &bit);
        if (r != EDEV_OK) return r;
        if (bit) v |= (uint8_t)(1u << i);
    }
    *value = v;
    return EDEV_OK;
}

void edev_onewire_dev_init(edev_onewire_dev_t *dev, edev_onewire_bus_t *bus,
                           const uint8_t *rom) {
    if (!dev) return;

    dev->bus = bus;
    memset(dev->rom, 0, sizeof dev->rom);
    dev->rom_valid = false;

    if (rom) {
        memcpy(dev->rom, rom, sizeof dev->rom);
        dev->rom_valid = true;
    }
}

int edev_onewire_write_byte(edev_onewire_dev_t *dev, uint8_t value) {
    if (!dev || !dev->bus) return EDEV_ERR_INVAL;
    return wire_write_byte(dev->bus, value);
}

int edev_onewire_read_byte(edev_onewire_dev_t *dev, uint8_t *value) {
    if (!dev || !dev->bus || !value) return EDEV_ERR_INVAL;
    return wire_read_byte(dev->bus, value);
}

int edev_onewire_read_rom(edev_onewire_dev_t *dev, uint8_t rom[8]) {
    if (!dev || !dev->bus || !rom) return EDEV_ERR_INVAL;

    bool present = false;
    int r = edev_onewire_reset(dev->bus, &present);
    if (r != EDEV_OK) return r;
    if (!present) return EDEV_ERR_NACK;

    r = wire_write_byte(dev->bus, ONEWIRE_CMD_READ_ROM);
    if (r != EDEV_OK) return r;

    uint8_t buf[EDEV_ONEWIRE_ROM_LEN];
    for (int i = 0; i < EDEV_ONEWIRE_ROM_LEN; i++) {
        r = wire_read_byte(dev->bus, &buf[i]);
        if (r != EDEV_OK) return r;
    }

    if (edev_onewire_crc8(buf, EDEV_ONEWIRE_ROM_LEN - 1) != buf[7]) {
        dev->rom_valid = false;
        return EDEV_ERR_IO;
    }

    memcpy(rom, buf, EDEV_ONEWIRE_ROM_LEN);
    memcpy(dev->rom, buf, EDEV_ONEWIRE_ROM_LEN);
    dev->rom_valid = true;
    return EDEV_OK;
}

int edev_onewire_select(edev_onewire_dev_t *dev) {
    if (!dev || !dev->bus) return EDEV_ERR_INVAL;

    bool present = false;
    int r = edev_onewire_reset(dev->bus, &present);
    if (r != EDEV_OK) return r;
    if (!present) return EDEV_ERR_NACK;

    if (!dev->rom_valid) return wire_write_byte(dev->bus, ONEWIRE_CMD_SKIP_ROM);

    r = wire_write_byte(dev->bus, ONEWIRE_CMD_MATCH_ROM);
    if (r != EDEV_OK) return r;

    for (int i = 0; i < EDEV_ONEWIRE_ROM_LEN; i++) {
        r = wire_write_byte(dev->bus, dev->rom[i]);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

int edev_onewire_skip_rom(edev_onewire_dev_t *dev) {
    if (!dev || !dev->bus) return EDEV_ERR_INVAL;

    bool present = false;
    int r = edev_onewire_reset(dev->bus, &present);
    if (r != EDEV_OK) return r;
    if (!present) return EDEV_ERR_NACK;

    return wire_write_byte(dev->bus, ONEWIRE_CMD_SKIP_ROM);
}

uint8_t edev_onewire_crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0;

    if (!data) return 0;

    for (size_t i = 0; i < len; i++) {
        uint8_t byte = data[i];
        for (int bit = 0; bit < 8; bit++) {
            uint8_t mix = (uint8_t)((crc ^ byte) & 0x01u);
            crc >>= 1;
            if (mix) crc ^= 0x8Cu;
            byte >>= 1;
        }
    }
    return crc;
}

void edev_onewire_search_init(edev_onewire_search_t *s) {
    if (!s) return;
    memset(s, 0, sizeof *s);
}

int edev_onewire_search(edev_onewire_bus_t *bus, edev_onewire_search_t *s,
                        uint8_t rom[8]) {
    if (!bus || !s || !rom) return EDEV_ERR_INVAL;

    /* The previous call found the last device: restart on the next call. */
    if (s->last_device) {
        s->last_device = 0;
        s->last_discrepancy = 0;
        s->started = false;
        memset(s->rom, 0, sizeof s->rom);
        return EDEV_ERR_NACK;
    }

    if (!s->started) {
        s->last_discrepancy = 0;
        memset(s->rom, 0, sizeof s->rom);
        s->started = true;
    }

    bool present = false;
    int r = edev_onewire_reset(bus, &present);
    if (r != EDEV_OK) return r;
    if (!present) return EDEV_ERR_NACK;

    r = wire_write_byte(bus, ONEWIRE_CMD_SEARCH_ROM);
    if (r != EDEV_OK) return r;

    int last_zero = 0;

    for (int bit = 1; bit <= 64; bit++) {
        bool id_bit = true;
        bool cmp_bit = true;

        r = edev_onewire_read_bit(bus, &id_bit);
        if (r != EDEV_OK) return r;
        r = edev_onewire_read_bit(bus, &cmp_bit);
        if (r != EDEV_OK) return r;

        /* Both bits high means every device dropped out at this branch. */
        if (id_bit && cmp_bit) {
            s->started = false;
            return EDEV_ERR_NACK;
        }

        bool direction;
        if (id_bit != cmp_bit) {
            /* All remaining devices have the same bit. */
            direction = id_bit;
        } else {
            /* Discrepancy: choose a branch, remembering the zero branch. */
            int index = (bit - 1) / 8;
            uint8_t mask = (uint8_t)(1u << ((bit - 1) % 8));

            if (bit < s->last_discrepancy) {
                direction = (s->rom[index] & mask) != 0;
            } else {
                direction = (bit == s->last_discrepancy);
            }
            if (!direction) last_zero = bit;
        }

        int index = (bit - 1) / 8;
        uint8_t mask = (uint8_t)(1u << ((bit - 1) % 8));
        if (direction) s->rom[index] |= mask;
        else           s->rom[index] &= (uint8_t)~mask;

        r = edev_onewire_write_bit(bus, direction);
        if (r != EDEV_OK) return r;
    }

    s->last_discrepancy = last_zero;
    if (last_zero == 0) s->last_device = 1;

    memcpy(rom, s->rom, EDEV_ONEWIRE_ROM_LEN);
    return EDEV_OK;
}
