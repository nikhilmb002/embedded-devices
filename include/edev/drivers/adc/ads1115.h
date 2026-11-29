#ifndef EDEV_ADS1115_H
#define EDEV_ADS1115_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "edev/edev_errors.h"
#include "edev/bus/i2c_dev.h"
#include "edev/drivers/adc/ads1115_regs.h"

typedef enum {
    ADS1115_MUX_DIFF_0_1 = ADS1115_MUX_DIFF_0_1,
    ADS1115_MUX_DIFF_0_3 = ADS1115_MUX_DIFF_0_3,
    ADS1115_MUX_DIFF_1_3 = ADS1115_MUX_DIFF_1_3,
    ADS1115_MUX_DIFF_2_3 = ADS1115_MUX_DIFF_2_3,
    ADS1115_MUX_SINGLE_0 = ADS1115_MUX_SINGLE_0,
    ADS1115_MUX_SINGLE_1 = ADS1115_MUX_SINGLE_1,
    ADS1115_MUX_SINGLE_2 = ADS1115_MUX_SINGLE_2,
    ADS1115_MUX_SINGLE_3 = ADS1115_MUX_SINGLE_3,
} ads1115_mux_t;

typedef enum {
    ADS1115_PGA_6_144V = ADS1115_PGA_6_144V,
    ADS1115_PGA_4_096V = ADS1115_PGA_4_096V,
    ADS1115_PGA_2_048V = ADS1115_PGA_2_048V,
    ADS1115_PGA_1_024V = ADS1115_PGA_1_024V,
    ADS1115_PGA_0_512V = ADS1115_PGA_0_512V,
    ADS1115_PGA_0_256V = ADS1115_PGA_0_256V,
} ads1115_pga_t;

typedef enum {
    ADS1115_DR_8SPS   = ADS1115_DR_8SPS,
    ADS1115_DR_16SPS  = ADS1115_DR_16SPS,
    ADS1115_DR_32SPS  = ADS1115_DR_32SPS,
    ADS1115_DR_64SPS  = ADS1115_DR_64SPS,
    ADS1115_DR_128SPS = ADS1115_DR_128SPS,
    ADS1115_DR_250SPS = ADS1115_DR_250SPS,
    ADS1115_DR_475SPS = ADS1115_DR_475SPS,
    ADS1115_DR_860SPS = ADS1115_DR_860SPS,
} ads1115_drate_t;

typedef enum {
    ADS1115_MODE_CONTINUOUS = ADS1115_MODE_CONTINUOUS,
    ADS1115_MODE_SINGLE     = ADS1115_MODE_SINGLE,
} ads1115_mode_t;

typedef struct {
    edev_i2c_dev_t dev;
    ads1115_mux_t  mux;
    ads1115_pga_t  pga;
    ads1115_drate_t drate;
    ads1115_mode_t mode;
    uint16_t       config;   /* cached config register */
} ads1115_t;

int ads1115_init(ads1115_t *a, edev_i2c_bus_t *bus, uint8_t addr);

int ads1115_configure(ads1115_t *a, ads1115_mux_t mux, ads1115_pga_t pga,
                      ads1115_drate_t drate, ads1115_mode_t mode);

int ads1115_read_config(ads1115_t *a, uint16_t *config);

/* Single-shot: configure (if changed) is not implicit; call trigger then wait/read. */
int ads1115_trigger(ads1115_t *a);
int ads1115_wait_ready(ads1115_t *a, uint32_t timeout_ms);
int ads1115_read_raw(ads1115_t *a, int16_t *raw);
int ads1115_read_voltage(ads1115_t *a, float *volts);

/* Convenience: configure + trigger + wait + read. */
int ads1115_read_channel(ads1115_t *a, ads1115_mux_t mux, ads1115_pga_t pga,
                         ads1115_drate_t drate, int16_t *raw);

/* Comparator thresholds (raw ADC codes). */
int ads1115_set_thresholds(ads1115_t *a, int16_t lo, int16_t hi);

/* Voltage scale for the current PGA (FSR / 32768). */
float ads1115_lsb_volts(const ads1115_t *a);

#endif /* EDEV_ADS1115_H */