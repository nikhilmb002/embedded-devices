#ifndef EDEV_DS18B20_H
#define EDEV_DS18B20_H

#include <stdint.h>
#include <stdbool.h>
#include "edev/edev_errors.h"
#include "edev/bus/onewire_dev.h"
#include "edev/drivers/sensor/ds18b20_regs.h"

typedef enum {
    DS18B20_RES_9BIT  = 0,
    DS18B20_RES_10BIT = 1,
    DS18B20_RES_11BIT = 2,
    DS18B20_RES_12BIT = 3,
} ds18b20_res_t;

typedef struct {
    int16_t       raw;          /* signed raw temperature, 1/16 degree C */
    float         temp_c;
    int8_t        th;
    int8_t        tl;
    ds18b20_res_t resolution;
    uint8_t       config;
    uint8_t       bytes[DS18B20_SCRATCHPAD_LEN];
} ds18b20_scratchpad_t;

typedef struct {
    edev_onewire_dev_t dev;
    ds18b20_res_t      resolution;
    int8_t             th;
    int8_t             tl;
    bool               parasite;
} ds18b20_t;

/* rom may be NULL for a single sensor; commands then use SKIP ROM.
   On a multi-drop bus pass the ROM found with ds18b20_search_next(). */
int ds18b20_init(ds18b20_t *d, edev_onewire_bus_t *bus, const uint8_t *rom);
int ds18b20_is_present(ds18b20_t *d);
int ds18b20_read_rom(ds18b20_t *d, uint8_t rom[8]);

/* Read the 9-byte scratchpad, validate its CRC and decode the temperature. */
int ds18b20_read_scratchpad(ds18b20_t *d, ds18b20_scratchpad_t *sp);
int ds18b20_read_raw(ds18b20_t *d, int16_t *raw);

/* Start a conversion, wait for it and read the result. */
int ds18b20_read_temperature(ds18b20_t *d, float *temp_c);

int ds18b20_convert(ds18b20_t *d);
int ds18b20_wait(ds18b20_t *d, uint32_t timeout_ms);
uint32_t ds18b20_conversion_ms(ds18b20_res_t res);

/* Scratchpad settings. They stay in RAM until ds18b20_copy_scratchpad(). */
int ds18b20_set_resolution(ds18b20_t *d, ds18b20_res_t res);
int ds18b20_get_resolution(ds18b20_t *d, ds18b20_res_t *res);
int ds18b20_set_alarm(ds18b20_t *d, int8_t th, int8_t tl);
int ds18b20_alarm(ds18b20_t *d, bool *alarm);

/* Copy RAM settings to EEPROM and restore them again. */
int ds18b20_copy_scratchpad(ds18b20_t *d);
int ds18b20_recall_scratchpad(ds18b20_t *d);

/* READ POWER SUPPLY: true means the device is parasite powered. */
int ds18b20_read_power_supply(ds18b20_t *d, bool *parasite);
int ds18b20_set_parasite_power(ds18b20_t *d, bool parasite);

/* Multi-drop enumeration. Only family 0x28 devices with a valid ROM CRC are
   returned. Continue until EDEV_ERR_NACK. */
typedef edev_onewire_search_t ds18b20_search_t;

void ds18b20_search_init(ds18b20_search_t *s);
int ds18b20_search_next(edev_onewire_bus_t *bus, ds18b20_search_t *s,
                        uint8_t rom[8]);

#endif /* EDEV_DS18B20_H */
