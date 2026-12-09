#ifndef EDEV_DS18B20_SIM_H
#define EDEV_DS18B20_SIM_H

#include <stdint.h>
#include <stdbool.h>
#include "edev/bus/bus_onewire.h"

#define DS18B20_SIM_MAX_DEVICES 4

typedef struct {
    uint8_t rom[8];
    int16_t temp_raw;
    uint8_t th;
    uint8_t tl;
    uint8_t config;
    uint8_t eeprom_th;
    uint8_t eeprom_tl;
    uint8_t eeprom_config;
    bool    parasite;
    bool    conversion_pending;
    bool    bad_crc;
    uint8_t scratch[9];
} ds18b20_sim_dev_t;

typedef enum {
    DS18B20_SIM_IDLE = 0,
    DS18B20_SIM_ROM_CMD,
    DS18B20_SIM_MATCH_ROM,
    DS18B20_SIM_FUNC_CMD,
    DS18B20_SIM_WRITE_SCRATCH,
    DS18B20_SIM_SEARCH,
    DS18B20_SIM_CONVERTING,
} ds18b20_sim_state_t;

typedef struct {
    ds18b20_sim_dev_t dev[DS18B20_SIM_MAX_DEVICES];
    int n_devices;

    bool fail_next;
    int  n_resets;
    bool pullup;
    int  n_pullups;

    ds18b20_sim_state_t state;
    uint8_t in_byte;
    int     in_bits;
    uint8_t match_rom[8];
    int     match_bytes;
    uint8_t write_buf[3];
    int     write_bytes;
    int     selected;           /* -1 = all devices / no match */

    bool    out_bits[128];
    int     out_len;
    int     out_pos;

    bool    search_candidate[DS18B20_SIM_MAX_DEVICES];
    int     search_bit;
    int     search_read_phase;
    bool    search_id_bit;
    bool    search_cmp_bit;
    int     search_found;

    int     conversion_polls;
} ds18b20_sim_t;

/* ctx must outlive the bus. Add devices with ds18b20_sim_add(). */
void ds18b20_sim_init(edev_onewire_bus_t *bus, ds18b20_sim_t *ctx);

/* Returns the new device index, or EDEV_ERR_INVAL when the table is full.
   rom must include a valid CRC byte. */
int ds18b20_sim_add(ds18b20_sim_t *ctx, const uint8_t rom[8], int16_t temp_raw);

/* Change the raw temperature (1/16 degree C) of one simulated device. */
void ds18b20_sim_set_temp(ds18b20_sim_t *ctx, int index, int16_t temp_raw);

#endif /* EDEV_DS18B20_SIM_H */
