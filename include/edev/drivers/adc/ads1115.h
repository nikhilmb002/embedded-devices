#ifndef EDEV_ADS1115_H
#define EDEV_ADS1115_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "edev/edev_errors.h"
#include "edev/bus/i2c_dev.h"
#include "edev/drivers/adc/ads1115_regs.h"

typedef struct {
    edev_i2c_dev_t dev;
    uint16_t       mux;
    uint16_t       pga;
    uint16_t       drate;
    uint16_t       mode;
    uint16_t       comp_mode;
    uint16_t       comp_pol;
    uint16_t       comp_latch;
    uint16_t       comp_que;
    uint16_t       config;   /* cached config register */
} ads1115_t;

int ads1115_init(ads1115_t *a, edev_i2c_bus_t *bus, uint8_t addr);

int ads1115_configure(ads1115_t *a, uint16_t mux, uint16_t pga,
                      uint16_t drate, uint16_t mode);

int ads1115_read_config(ads1115_t *a, uint16_t *config);

/* Single-shot: configure (if changed) is not implicit; call trigger then wait/read. */
int ads1115_trigger(ads1115_t *a);
int ads1115_wait_ready(ads1115_t *a, uint32_t timeout_ms);
int ads1115_read_raw(ads1115_t *a, int16_t *raw);
int ads1115_read_voltage(ads1115_t *a, float *volts);

/* Convenience: configure + trigger + wait + read. */
int ads1115_read_channel(ads1115_t *a, uint16_t mux, uint16_t pga,
                         uint16_t drate, int16_t *raw);

/* Comparator thresholds (raw ADC codes). */
int ads1115_set_thresholds(ads1115_t *a, int16_t lo, int16_t hi);

/* Comparator configuration (mode/pol/latch/que). Writes config register. */
int ads1115_set_comparator(ads1115_t *a, uint16_t mode, uint16_t pol,
                           uint16_t latch, uint16_t que);

/* Continuous mode: configure and start continuous conversions. */
int ads1115_start_continuous(ads1115_t *a, uint16_t mux, uint16_t pga,
                             uint16_t drate);

/* Read the latest conversion (continuous or single-shot). */
int ads1115_read_conversion(ads1115_t *a, int16_t *raw);

/* Voltage scale for the current PGA (FSR / 32768). */
float ads1115_lsb_volts(const ads1115_t *a);

#endif /* EDEV_ADS1115_H */