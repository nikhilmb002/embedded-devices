#include "edev/drivers/adc/ads1115.h"
#include "edev/edev_delay.h"
#include <string.h>

static uint16_t pga_fsr(uint16_t pga) {
    switch (pga) {
        case ADS1115_PGA_6_144V: return 6144;
        case ADS1115_PGA_4_096V: return 4096;
        case ADS1115_PGA_2_048V: return 2048;
        case ADS1115_PGA_1_024V: return 1024;
        case ADS1115_PGA_0_512V: return 512;
        case ADS1115_PGA_0_256V: return 256;
        default: return 2048;
    }
}

static int write_reg(edev_i2c_dev_t *dev, uint8_t reg, uint16_t value) {
    uint8_t buf[3] = { reg, (uint8_t)(value >> 8), (uint8_t)(value & 0xFF) };
    return edev_i2c_dev_write(dev, buf, sizeof(buf));
}

static int read_reg(edev_i2c_dev_t *dev, uint8_t reg, uint16_t *value) {
    uint8_t buf[2];
    int r = edev_i2c_dev_read_regs(dev, reg, buf, 2);
    if (r != EDEV_OK) return r;
    *value = ((uint16_t)buf[0] << 8) | buf[1];
    return EDEV_OK;
}

static uint16_t build_config(const ads1115_t *a) {
    return (uint16_t)(a->mux | a->pga | a->mode | a->drate |
                      a->comp_mode | a->comp_pol | a->comp_latch | a->comp_que);
}

int ads1115_init(ads1115_t *a, edev_i2c_bus_t *bus, uint8_t addr) {
    if (!a || !bus) return EDEV_ERR_INVAL;
    memset(a, 0, sizeof *a);
    edev_i2c_dev_init(&a->dev, bus, addr);
    a->mux = ADS1115_MUX_SINGLE_0;
    a->pga = ADS1115_PGA_2_048V;
    a->drate = ADS1115_DR_128SPS;
    a->mode = ADS1115_MODE_SINGLE;
    a->comp_mode = ADS1115_COMP_TRADITIONAL;
    a->comp_pol = ADS1115_COMP_POL_LOW;
    a->comp_latch = ADS1115_COMP_NONLATCH;
    a->comp_que = ADS1115_COMP_QUE_DISABLE;
    a->config = build_config(a); /* idle (OS=0) */
    /* Try a probe read of config to ensure device present. */
    uint16_t cfg = 0;
    int r = read_reg(&a->dev, ADS1115_REG_CONFIG, &cfg);
    if (r != EDEV_OK) return r;
    return EDEV_OK;
}

int ads1115_configure(ads1115_t *a, uint16_t mux, uint16_t pga,
                      uint16_t drate, uint16_t mode) {
    if (!a) return EDEV_ERR_INVAL;
    a->mux = mux;
    a->pga = pga;
    a->drate = drate;
    a->mode = mode;
    a->config = build_config(a);
    return EDEV_OK;
}

int ads1115_read_config(ads1115_t *a, uint16_t *config) {
    if (!a || !config) return EDEV_ERR_INVAL;
    return read_reg(&a->dev, ADS1115_REG_CONFIG, config);
}

int ads1115_trigger(ads1115_t *a) {
    if (!a) return EDEV_ERR_INVAL;
    uint16_t cfg = build_config(a) | ADS1115_OS_SINGLE;
    a->config = cfg;
    return write_reg(&a->dev, ADS1115_REG_CONFIG, cfg);
}

int ads1115_wait_ready(ads1115_t *a, uint32_t timeout_ms) {
    if (!a) return EDEV_ERR_INVAL;
    while (timeout_ms-- > 0 || timeout_ms == (uint32_t)-1) {
        uint16_t cfg = 0;
        int r = read_reg(&a->dev, ADS1115_REG_CONFIG, &cfg);
        if (r != EDEV_OK) return r;
        if (cfg & ADS1115_OS_MASK) return EDEV_OK;
        if (timeout_ms == 0) break;
        edev_delay_ms(1);
    }
    return EDEV_ERR_TIMEOUT;
}

int ads1115_read_raw(ads1115_t *a, int16_t *raw) {
    if (!a || !raw) return EDEV_ERR_INVAL;
    uint16_t v = 0;
    int r = read_reg(&a->dev, ADS1115_REG_CONVERSION, &v);
    if (r != EDEV_OK) return r;
    *raw = (int16_t)v;
    return EDEV_OK;
}

int ads1115_read_voltage(ads1115_t *a, float *volts) {
    if (!a || !volts) return EDEV_ERR_INVAL;
    int16_t raw = 0;
    int r = ads1115_read_raw(a, &raw);
    if (r != EDEV_OK) return r;
    *volts = (float)raw * ads1115_lsb_volts(a);
    return EDEV_OK;
}

int ads1115_read_channel(ads1115_t *a, uint16_t mux, uint16_t pga,
                         uint16_t drate, int16_t *raw) {
    if (!a || !raw) return EDEV_ERR_INVAL;
    ads1115_configure(a, mux, pga, drate, ADS1115_MODE_SINGLE);
    int r = ads1115_trigger(a);
    if (r != EDEV_OK) return r;
    r = ads1115_wait_ready(a, 1000);
    if (r != EDEV_OK) return r;
    return ads1115_read_raw(a, raw);
}

int ads1115_set_thresholds(ads1115_t *a, int16_t lo, int16_t hi) {
    if (!a) return EDEV_ERR_INVAL;
    int r = write_reg(&a->dev, ADS1115_REG_LO_THRESH, (uint16_t)lo);
    if (r != EDEV_OK) return r;
    return write_reg(&a->dev, ADS1115_REG_HI_THRESH, (uint16_t)hi);
}

int ads1115_set_comparator(ads1115_t *a, uint16_t mode, uint16_t pol,
                           uint16_t latch, uint16_t que) {
    if (!a) return EDEV_ERR_INVAL;
    a->comp_mode = mode;
    a->comp_pol = pol;
    a->comp_latch = latch;
    a->comp_que = que;
    a->config = build_config(a);
    return write_reg(&a->dev, ADS1115_REG_CONFIG, a->config);
}

int ads1115_start_continuous(ads1115_t *a, uint16_t mux, uint16_t pga,
                             uint16_t drate) {
    if (!a) return EDEV_ERR_INVAL;
    ads1115_configure(a, mux, pga, drate, ADS1115_MODE_CONTINUOUS);
    a->config = build_config(a); /* OS=0 for continuous */
    return write_reg(&a->dev, ADS1115_REG_CONFIG, a->config);
}

int ads1115_read_conversion(ads1115_t *a, int16_t *raw) {
    return ads1115_read_raw(a, raw);
}

float ads1115_lsb_volts(const ads1115_t *a) {
    if (!a) return 0.0f;
    return (pga_fsr(a->pga) / 1000.0f) / 32768.0f;
}