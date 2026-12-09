#include "edev/drivers/sensor/ds18b20.h"
#include "edev/edev_delay.h"
#include <string.h>

static int write_scratchpad(ds18b20_t *d, int8_t th, int8_t tl, uint8_t config) {
    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    uint8_t buf[4] = {
        DS18B20_CMD_WRITE_SCRATCH,
        (uint8_t)th,
        (uint8_t)tl,
        config,
    };
    for (size_t i = 0; i < sizeof buf; i++) {
        r = edev_onewire_write_byte(&d->dev, buf[i]);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

uint32_t ds18b20_conversion_ms(ds18b20_res_t res) {
    switch (res) {
        case DS18B20_RES_9BIT:  return DS18B20_CONV_MS_9BIT;
        case DS18B20_RES_10BIT: return DS18B20_CONV_MS_10BIT;
        case DS18B20_RES_11BIT: return DS18B20_CONV_MS_11BIT;
        case DS18B20_RES_12BIT: return DS18B20_CONV_MS_12BIT;
        default:                return DS18B20_CONV_MS_12BIT;
    }
}

int ds18b20_init(ds18b20_t *d, edev_onewire_bus_t *bus, const uint8_t *rom) {
    if (!d || !bus) return EDEV_ERR_INVAL;

    edev_onewire_dev_init(&d->dev, bus, rom);
    d->resolution = DS18B20_RES_12BIT;
    d->th = 75;
    d->tl = 70;
    d->parasite = false;

    if (rom) {
        if (rom[0] != DS18B20_FAMILY_CODE) return EDEV_ERR_INVAL;
        if (edev_onewire_crc8(rom, EDEV_ONEWIRE_ROM_LEN - 1) != rom[7])
            return EDEV_ERR_INVAL;
    }

    bool present = false;
    int r = edev_onewire_reset(bus, &present);
    if (r != EDEV_OK) return r;
    if (!present) return EDEV_ERR_NACK;
    return EDEV_OK;
}

int ds18b20_is_present(ds18b20_t *d) {
    if (!d || !d->dev.bus) return EDEV_ERR_INVAL;

    bool present = false;
    int r = edev_onewire_reset(d->dev.bus, &present);
    if (r != EDEV_OK) return r;
    return present ? EDEV_OK : EDEV_ERR_NACK;
}

int ds18b20_read_rom(ds18b20_t *d, uint8_t rom[8]) {
    if (!d || !rom) return EDEV_ERR_INVAL;

    int r = edev_onewire_read_rom(&d->dev, rom);
    if (r != EDEV_OK) return r;
    if (rom[0] != DS18B20_FAMILY_CODE) {
        d->dev.rom_valid = false;
        return EDEV_ERR_IO;
    }
    return EDEV_OK;
}

int ds18b20_read_scratchpad(ds18b20_t *d, ds18b20_scratchpad_t *sp) {
    if (!d || !sp) return EDEV_ERR_INVAL;

    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    r = edev_onewire_write_byte(&d->dev, DS18B20_CMD_READ_SCRATCH);
    if (r != EDEV_OK) return r;

    uint8_t buf[DS18B20_SCRATCHPAD_LEN];
    for (int i = 0; i < DS18B20_SCRATCHPAD_LEN; i++) {
        r = edev_onewire_read_byte(&d->dev, &buf[i]);
        if (r != EDEV_OK) return r;
    }

    if (edev_onewire_crc8(buf, DS18B20_SCRATCHPAD_LEN - 1) !=
        buf[DS18B20_SCRATCH_CRC]) {
        return EDEV_ERR_IO;
    }

    memcpy(sp->bytes, buf, sizeof sp->bytes);
    sp->raw = (int16_t)(((uint16_t)buf[DS18B20_SCRATCH_TEMP_MSB] << 8) |
                        buf[DS18B20_SCRATCH_TEMP_LSB]);
    sp->temp_c = (float)sp->raw / (float)DS18B20_RAW_PER_C;
    sp->th = (int8_t)buf[DS18B20_SCRATCH_TH];
    sp->tl = (int8_t)buf[DS18B20_SCRATCH_TL];
    sp->config = buf[DS18B20_SCRATCH_CONFIG];
    sp->resolution = (ds18b20_res_t)
        ((sp->config & DS18B20_CONFIG_RES_MASK) >> 5);

    d->resolution = sp->resolution;
    d->th = sp->th;
    d->tl = sp->tl;
    return EDEV_OK;
}

int ds18b20_read_raw(ds18b20_t *d, int16_t *raw) {
    if (!d || !raw) return EDEV_ERR_INVAL;

    ds18b20_scratchpad_t sp;
    int r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;
    *raw = sp.raw;
    return EDEV_OK;
}

int ds18b20_convert(ds18b20_t *d) {
    if (!d) return EDEV_ERR_INVAL;

    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    r = edev_onewire_write_byte(&d->dev, DS18B20_CMD_CONVERT_T);
    if (r != EDEV_OK) return r;

    if (d->parasite) {
        r = edev_onewire_set_pullup(d->dev.bus, true);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

int ds18b20_wait(ds18b20_t *d, uint32_t timeout_ms) {
    if (!d || !d->dev.bus) return EDEV_ERR_INVAL;

    if (d->parasite) {
        /* The bus is powering the device, so read time slots cannot be used. */
        edev_delay_ms(ds18b20_conversion_ms(d->resolution));
        return edev_onewire_set_pullup(d->dev.bus, false);
    }

    while (1) {
        bool ready = false;
        int r = edev_onewire_read_bit(d->dev.bus, &ready);
        if (r != EDEV_OK) return r;
        if (ready) return EDEV_OK;

        if (timeout_ms == 0) return EDEV_ERR_TIMEOUT;
        edev_delay_ms(1);
        timeout_ms--;
    }
}

int ds18b20_read_temperature(ds18b20_t *d, float *temp_c) {
    if (!d || !temp_c) return EDEV_ERR_INVAL;

    int r = ds18b20_convert(d);
    if (r != EDEV_OK) return r;

    r = ds18b20_wait(d, 1000);
    if (r != EDEV_OK) return r;

    ds18b20_scratchpad_t sp;
    r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;

    *temp_c = sp.temp_c;
    return EDEV_OK;
}

int ds18b20_set_resolution(ds18b20_t *d, ds18b20_res_t res) {
    if (!d) return EDEV_ERR_INVAL;
    if ((unsigned)res > DS18B20_RES_12BIT) return EDEV_ERR_INVAL;

    ds18b20_scratchpad_t sp;
    int r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;

    uint8_t config = (uint8_t)((sp.config & (uint8_t)~DS18B20_CONFIG_RES_MASK) |
                               (uint8_t)((unsigned)res << 5));
    r = write_scratchpad(d, sp.th, sp.tl, config);
    if (r != EDEV_OK) return r;

    d->resolution = res;
    return EDEV_OK;
}

int ds18b20_get_resolution(ds18b20_t *d, ds18b20_res_t *res) {
    if (!d || !res) return EDEV_ERR_INVAL;

    ds18b20_scratchpad_t sp;
    int r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;
    *res = sp.resolution;
    return EDEV_OK;
}

int ds18b20_set_alarm(ds18b20_t *d, int8_t th, int8_t tl) {
    if (!d) return EDEV_ERR_INVAL;

    ds18b20_scratchpad_t sp;
    int r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;

    r = write_scratchpad(d, th, tl, sp.config);
    if (r != EDEV_OK) return r;

    d->th = th;
    d->tl = tl;
    return EDEV_OK;
}

int ds18b20_alarm(ds18b20_t *d, bool *alarm) {
    if (!d || !alarm) return EDEV_ERR_INVAL;

    ds18b20_scratchpad_t sp;
    int r = ds18b20_read_scratchpad(d, &sp);
    if (r != EDEV_OK) return r;

    int16_t hi = (int16_t)sp.th * DS18B20_RAW_PER_C;
    int16_t lo = (int16_t)sp.tl * DS18B20_RAW_PER_C;
    *alarm = (sp.raw > hi) || (sp.raw < lo);
    return EDEV_OK;
}

int ds18b20_copy_scratchpad(ds18b20_t *d) {
    if (!d) return EDEV_ERR_INVAL;

    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    r = edev_onewire_write_byte(&d->dev, DS18B20_CMD_COPY_SCRATCH);
    if (r != EDEV_OK) return r;

    if (d->parasite) {
        r = edev_onewire_set_pullup(d->dev.bus, true);
        if (r != EDEV_OK) return r;
    }

    edev_delay_ms(10);

    if (d->parasite) {
        r = edev_onewire_set_pullup(d->dev.bus, false);
        if (r != EDEV_OK) return r;
    }
    return EDEV_OK;
}

int ds18b20_recall_scratchpad(ds18b20_t *d) {
    if (!d) return EDEV_ERR_INVAL;

    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    r = edev_onewire_write_byte(&d->dev, DS18B20_CMD_RECALL_E2);
    if (r != EDEV_OK) return r;

    edev_delay_ms(1);
    return EDEV_OK;
}

int ds18b20_read_power_supply(ds18b20_t *d, bool *parasite) {
    if (!d || !parasite) return EDEV_ERR_INVAL;

    int r = edev_onewire_select(&d->dev);
    if (r != EDEV_OK) return r;

    r = edev_onewire_write_byte(&d->dev, DS18B20_CMD_READ_POWER);
    if (r != EDEV_OK) return r;

    bool bit = true;
    r = edev_onewire_read_bit(d->dev.bus, &bit);
    if (r != EDEV_OK) return r;

    *parasite = !bit;
    d->parasite = *parasite;
    return EDEV_OK;
}

int ds18b20_set_parasite_power(ds18b20_t *d, bool parasite) {
    if (!d) return EDEV_ERR_INVAL;

    d->parasite = parasite;
    if (!parasite) {
        int r = edev_onewire_set_pullup(d->dev.bus, false);
        if (r != EDEV_OK && r != EDEV_ERR_NOSUPPORT) return r;
    }
    return EDEV_OK;
}

void ds18b20_search_init(ds18b20_search_t *s) {
    edev_onewire_search_init(s);
}

int ds18b20_search_next(edev_onewire_bus_t *bus, ds18b20_search_t *s,
                        uint8_t rom[8]) {
    if (!bus || !s || !rom) return EDEV_ERR_INVAL;

    while (1) {
        int r = edev_onewire_search(bus, s, rom);
        if (r != EDEV_OK) return r;

        if (rom[0] != DS18B20_FAMILY_CODE) continue;
        if (edev_onewire_crc8(rom, EDEV_ONEWIRE_ROM_LEN - 1) != rom[7]) continue;
        return EDEV_OK;
    }
}
