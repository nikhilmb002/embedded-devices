#include "edev/drivers/sensor/mpu6050.h"
#include "edev/edev_delay.h"
#include <math.h>

int mpu6050_update_bits(mpu6050_t *m, uint8_t reg, uint8_t mask, uint8_t value) {
    
    if (!m) return EDEV_ERR_INVAL;
    uint8_t v;
    int r = edev_i2c_dev_read_regs(&m->dev, reg, &v, 1);
    if (r != EDEV_OK) return r;
    v = (uint8_t)((v & ~mask) | (value & mask));
    return edev_i2c_dev_write_reg(&m->dev, reg, v);
}

int mpu6050_who_am_i(mpu6050_t *m, uint8_t *id) {

    if (!m || !id) return EDEV_ERR_INVAL;
    return edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_WHO_AM_I, id, 1);
}

int mpu6050_reset(mpu6050_t *m) {

    if (!m) return EDEV_ERR_INVAL;
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_PWR_MGMT_1, MPU6050_PWR1_DEVICE_RESET);
    if (r != EDEV_OK) return r;
    edev_delay_ms(100);                       /* datasheet: wait for reset to finish */
    return EDEV_OK;
}

int mpu6050_sleep(mpu6050_t *m, bool sleep) {

    return mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_1, MPU6050_PWR1_SLEEP,
                               sleep ? MPU6050_PWR1_SLEEP : 0);
}

int mpu6050_init(mpu6050_t *m, edev_i2c_bus_t *bus, uint8_t addr) {

    if (!m || !bus) return EDEV_ERR_INVAL;
    
    edev_i2c_dev_init(&m->dev, bus, addr);

    int r = edev_i2c_dev_probe(&m->dev);           /* does anything ACK this address? */
    
    if (r != EDEV_OK) return r;

    uint8_t id = 0;
    r = mpu6050_who_am_i(m, &id);
    
    if (r != EDEV_OK) return r;
    
    m->who_am_i = id;
    switch (id) {
    case 0x68: m->chip = MPU6050_CHIP_MPU6050; break;
    case 0x70: m->chip = MPU6050_CHIP_MPU6500; break;
    default:   m->chip = MPU6050_CHIP_OTHER;   break;   /* still continue */
    }

    r = mpu6050_reset(m);
    
    if (r != EDEV_OK) return r;

    /* Wake up and select the gyro-X PLL clock in a single write:
     * SLEEP = 0, CLKSEL = 1. */
    r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_PWR_MGMT_1, 0x01);
    if (r != EDEV_OK) return r;

    /* known defaults after reset */
    m->accel_range = MPU6050_ACCEL_2G;
    m->gyro_range  = MPU6050_GYRO_250DPS;
    m->dlpf        = MPU6050_DLPF_260HZ;
    m->bias = (mpu6050_raw_t){0};

    return EDEV_OK;
}

int mpu6050_set_accel_range(mpu6050_t *m, mpu6050_accel_range_t range) {

    if (!m || range > MPU6050_ACCEL_16G) return EDEV_ERR_INVAL;
    int r = mpu6050_update_bits(m, MPU6050_REG_ACCEL_CONFIG, MPU6050_FS_SEL_MASK,
                                (uint8_t)(range << MPU6050_FS_SEL_SHIFT));
    if (r == EDEV_OK) m->accel_range = range;
    return r;
}

int mpu6050_set_gyro_range(mpu6050_t *m, mpu6050_gyro_range_t range) {

    if (!m || range > MPU6050_GYRO_2000DPS) return EDEV_ERR_INVAL;
    int r = mpu6050_update_bits(m, MPU6050_REG_GYRO_CONFIG, MPU6050_FS_SEL_MASK,
                                (uint8_t)(range << MPU6050_FS_SEL_SHIFT));
    if (r == EDEV_OK) m->gyro_range = range;
    return r;
}

int mpu6050_set_dlpf(mpu6050_t *m, mpu6050_dlpf_t dlpf) {

    if (!m || dlpf > MPU6050_DLPF_5HZ) return EDEV_ERR_INVAL;
    int r = mpu6050_update_bits(m, MPU6050_REG_CONFIG, MPU6050_DLPF_CFG_MASK, (uint8_t)dlpf);
    if (r == EDEV_OK) m->dlpf = (uint8_t)dlpf;
    return r;
}

int mpu6050_set_sample_rate(mpu6050_t *m, uint16_t hz) {

    if (!m || hz == 0) return EDEV_ERR_INVAL;
    uint16_t base = (m->dlpf == MPU6050_DLPF_260HZ) ? 8000 : 1000;
    uint16_t div  = (uint16_t)(base / hz);          /* rate = base / (1 + SMPLRT_DIV) */
    if (div < 1 || div > 256) return EDEV_ERR_INVAL;
    return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_SMPLRT_DIV, (uint8_t)(div - 1));
}

static int16_t be16(const uint8_t *p) {

    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);   /* chip sends high byte first */
}

int mpu6050_read_raw(mpu6050_t *m, mpu6050_raw_t *raw) {

    if (!m || !raw) return EDEV_ERR_INVAL;
    
    uint8_t b[14];
    int r = edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_ACCEL_XOUT_H, b, sizeof(b));
    
    if (r != EDEV_OK) return r;

    raw->ax   = (int16_t)(be16(&b[0])  - m->bias.ax);
    raw->ay   = (int16_t)(be16(&b[2])  - m->bias.ay);
    raw->az   = (int16_t)(be16(&b[4])  - m->bias.az);
    raw->temp = be16(&b[6]);
    raw->gx   = (int16_t)(be16(&b[8])  - m->bias.gx);
    raw->gy   = (int16_t)(be16(&b[10]) - m->bias.gy);
    raw->gz   = (int16_t)(be16(&b[12]) - m->bias.gz);

    return EDEV_OK;
}

void mpu6050_convert(const mpu6050_t *m, const mpu6050_raw_t *raw, mpu6050_data_t *out) {

    /* LSB per g and per deg/s for range settings 0..3 */
    static const float accel_lsb[4] = { 16384.0f, 8192.0f, 4096.0f, 2048.0f };
    static const float gyro_lsb[4]  = { 131.0f, 65.5f, 32.8f, 16.4f };

    float a = accel_lsb[m->accel_range];
    float g = gyro_lsb[m->gyro_range];

    out->ax = raw->ax / a;  out->ay = raw->ay / a;  out->az = raw->az / a;
    out->gx = raw->gx / g;  out->gy = raw->gy / g;  out->gz = raw->gz / g;

    if (m->chip == MPU6050_CHIP_MPU6500)
        out->temp_c = raw->temp / 333.87f + 21.0f;     /* MPU6500 formula */
    
    else
        out->temp_c = raw->temp / 340.0f + 36.53f;     /* MPU6050 formula */
}

int mpu6050_read(mpu6050_t *m, mpu6050_data_t *out) {

    if (!m || !out) return EDEV_ERR_INVAL;
    
    mpu6050_raw_t raw;
    int r = mpu6050_read_raw(m, &raw);
    
    if (r != EDEV_OK) return r;
    
    mpu6050_convert(m, &raw, out);
    return EDEV_OK;
}

int mpu6050_calibrate(mpu6050_t *m, uint16_t samples, bool level) {

    if (!m || samples == 0) return EDEV_ERR_INVAL;

    mpu6050_clear_bias(m);
    int32_t sx = 0, sy = 0, sz = 0, gx = 0, gy = 0, gz = 0;

    for (uint16_t i = 0; i < samples; i++) {
        mpu6050_raw_t r;
        int e = mpu6050_read_raw(m, &r);
        if (e != EDEV_OK) return e;
        sx += r.ax; sy += r.ay; sz += r.az;
        gx += r.gx; gy += r.gy; gz += r.gz;
        edev_delay_ms(5);
    }

    m->bias.ax = (int16_t)(sx / samples);
    m->bias.ay = (int16_t)(sy / samples);
    m->bias.az = (int16_t)(sz / samples);
    m->bias.gx = (int16_t)(gx / samples);
    m->bias.gy = (int16_t)(gy / samples);
    m->bias.gz = (int16_t)(gz / samples);

    if (level) {
        static const int16_t one_g[4] = { 16384, 8192, 4096, 2048 };
        m->bias.az = (int16_t)(m->bias.az - one_g[m->accel_range]);
    } else {
        m->bias.ax = m->bias.ay = m->bias.az = 0;   /* accel bias only valid when level */
    }
    return EDEV_OK;
}

void mpu6050_clear_bias(mpu6050_t *m) {

    if (m) m->bias = (mpu6050_raw_t){0};
}

int mpu6050_int_config(mpu6050_t *m, bool active_low, bool open_drain, bool latch) {

    uint8_t v = 0;
    
    if (active_low) v |= MPU6050_INT_LEVEL_LOW;
    if (open_drain) v |= MPU6050_INT_OPEN_DRAIN;
    if (latch)      v |= MPU6050_INT_LATCH_EN;
    
    v |= MPU6050_INT_RD_CLEAR;                       /* any read clears the status */
    uint8_t mask = MPU6050_INT_LEVEL_LOW | MPU6050_INT_OPEN_DRAIN |
                   MPU6050_INT_LATCH_EN | MPU6050_INT_RD_CLEAR;
    return mpu6050_update_bits(m, MPU6050_REG_INT_PIN_CFG, mask, v);
}

int mpu6050_int_enable(mpu6050_t *m, uint8_t mask) {

    if (!m) return EDEV_ERR_INVAL;
    return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_INT_ENABLE, mask);
}

int mpu6050_int_status(mpu6050_t *m, uint8_t *status) {

    if (!m || !status) return EDEV_ERR_INVAL;
    return edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_INT_STATUS, status, 1);
}

int mpu6050_motion_config(mpu6050_t *m, uint8_t threshold, uint8_t duration_ms) {

    if (!m) return EDEV_ERR_INVAL;
    
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_MOT_THR, threshold);
    
    if (r != EDEV_OK) return r;
    if (m->chip == MPU6050_CHIP_MPU6500)
        /* ACCEL_INTEL_CTRL: enable intelligence (bit 7) + compare with previous sample (bit 6) */
        return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_MOT_DETECT_CTRL, 0xC0);
    return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_MOT_DUR, duration_ms);
}

int mpu6050_freefall_config(mpu6050_t *m, uint8_t threshold, uint8_t duration_ms) {

    if (!m) return EDEV_ERR_INVAL;
    if (m->chip != MPU6050_CHIP_MPU6050) return EDEV_ERR_NOSUPPORT;
    
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_FF_THR, threshold);
    
    if (r != EDEV_OK) return r;
    return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_FF_DUR, duration_ms);
}

int mpu6050_zeromotion_config(mpu6050_t *m, uint8_t threshold, uint8_t duration_ms) {

    if (!m) return EDEV_ERR_INVAL;
    if (m->chip != MPU6050_CHIP_MPU6050) return EDEV_ERR_NOSUPPORT;
    
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_ZRMOT_THR, threshold);
    
    if (r != EDEV_OK) return r;
    return edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_ZRMOT_DUR, duration_ms);
}

static uint8_t fifo_sample_size(uint8_t s) {
    
    uint8_t n = 0;
    
    if (s & MPU6050_FIFO_ACCEL)  n += 6;
    if (s & MPU6050_FIFO_TEMP)   n += 2;
    if (s & MPU6050_FIFO_GYRO_X) n += 2;
    if (s & MPU6050_FIFO_GYRO_Y) n += 2;
    if (s & MPU6050_FIFO_GYRO_Z) n += 2;
    
    return n;
}

int mpu6050_fifo_reset(mpu6050_t *m) {

    int r = mpu6050_update_bits(m, MPU6050_REG_USER_CTRL, MPU6050_USER_FIFO_EN, 0);
    
    if (r != EDEV_OK) return r;
    
    return mpu6050_update_bits(m, MPU6050_REG_USER_CTRL,
                               MPU6050_USER_FIFO_RESET, MPU6050_USER_FIFO_RESET);
}

int mpu6050_fifo_start(mpu6050_t *m, uint8_t sources) {

    if (!m || sources == 0) return EDEV_ERR_INVAL;
    
    int r = mpu6050_fifo_reset(m);
    
    if (r != EDEV_OK) return r;
    r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_FIFO_EN, sources);
    
    if (r != EDEV_OK) return r;
    m->fifo_sources = sources;
    
    return mpu6050_update_bits(m, MPU6050_REG_USER_CTRL,
                               MPU6050_USER_FIFO_EN, MPU6050_USER_FIFO_EN);
}

int mpu6050_fifo_stop(mpu6050_t *m) {

    if (!m) return EDEV_ERR_INVAL;
    
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_FIFO_EN, 0);
    
    if (r != EDEV_OK) return r;
    return mpu6050_update_bits(m, MPU6050_REG_USER_CTRL, MPU6050_USER_FIFO_EN, 0);
}

int mpu6050_fifo_count(mpu6050_t *m, uint16_t *bytes) {

    if (!m || !bytes) return EDEV_ERR_INVAL;
    uint8_t b[2];
    
    int r = edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_FIFO_COUNT_H, b, 2);
    
    if (r != EDEV_OK) return r;
    *bytes = (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
    return EDEV_OK;
}

int mpu6050_fifo_read(mpu6050_t *m, mpu6050_raw_t *out, uint16_t max_samples, uint16_t *got) {

    if (!m || !out || !got || max_samples == 0) return EDEV_ERR_INVAL;
    
    *got = 0;
    uint8_t size = fifo_sample_size(m->fifo_sources);
    
    if (size == 0) return EDEV_ERR_INVAL;

    uint16_t bytes;
    int r = mpu6050_fifo_count(m, &bytes);
    
    if (r != EDEV_OK) return r;
    
    if (bytes >= 1024) {                     /* overflow: data is misaligned, restart */
        mpu6050_fifo_start(m, m->fifo_sources);
        return EDEV_ERR_IO;
    }

    uint16_t n = bytes / size;
    
    if (n > max_samples) n = max_samples;

    for (uint16_t i = 0; i < n; i++) {
        uint8_t b[14];
        r = edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_FIFO_R_W, b, size);
    
        if (r != EDEV_OK) return r;

        mpu6050_raw_t s = {0};
        uint8_t p = 0;
        uint8_t src = m->fifo_sources;
    
        if (src & MPU6050_FIFO_ACCEL)  { s.ax = be16(&b[p]); s.ay = be16(&b[p+2]); s.az = be16(&b[p+4]); p += 6; }
        if (src & MPU6050_FIFO_TEMP)   { s.temp = be16(&b[p]); p += 2; }
        if (src & MPU6050_FIFO_GYRO_X) { s.gx = be16(&b[p]); p += 2; }
        if (src & MPU6050_FIFO_GYRO_Y) { s.gy = be16(&b[p]); p += 2; }
        if (src & MPU6050_FIFO_GYRO_Z) { s.gz = be16(&b[p]); p += 2; }
    
        out[i] = s;
        (*got)++;
    }
    return EDEV_OK;
}

int mpu6050_set_clock(mpu6050_t *m, mpu6050_clock_t clk) {

    if (!m) return EDEV_ERR_INVAL;
    
    return mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_1,
                               MPU6050_PWR1_CLKSEL_MASK, (uint8_t)clk);
}

int mpu6050_temp_enable(mpu6050_t *m, bool enable) {

    return mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_1, MPU6050_PWR1_TEMP_DIS,
                               enable ? 0 : MPU6050_PWR1_TEMP_DIS);
}

int mpu6050_standby(mpu6050_t *m, uint8_t mask) {

    return mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_2, 0x3F, mask);
}

int mpu6050_cycle_start(mpu6050_t *m, mpu6050_lp_rate_t rate) {

    if (!m || rate > MPU6050_LP_40HZ) return EDEV_ERR_INVAL;
    int r;

    /* gyros off (cycle mode samples the accelerometer only) */
    r = mpu6050_standby(m, MPU6050_PWR2_STBY_XG | MPU6050_PWR2_STBY_YG | MPU6050_PWR2_STBY_ZG);
    
    if (r != EDEV_OK) return r;
    
    r = mpu6050_temp_enable(m, false);
    
    if (r != EDEV_OK) return r;

    if (m->chip == MPU6050_CHIP_MPU6500) {

        static const uint8_t odr[4] = { 2, 4, 6, 7 };   /* about 1, 4, 16, 31 Hz */
        r = edev_i2c_dev_write_reg(&m->dev, MPU6500_REG_ACCEL_CONFIG2, MPU6500_ACCEL_FCHOICE_B);
        if (r != EDEV_OK) return r;
        r = edev_i2c_dev_write_reg(&m->dev, MPU6500_REG_LP_ACCEL_ODR, odr[rate]);
    } else {
        
        r = mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_2, 0xC0,
                                (uint8_t)(rate << MPU6050_PWR2_LP_WAKE_SHIFT));
    }
    
    if (r != EDEV_OK) return r;

    return mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_1,
                               MPU6050_PWR1_CYCLE | MPU6050_PWR1_SLEEP, MPU6050_PWR1_CYCLE);
}

int mpu6050_cycle_stop(mpu6050_t *m) {

    if (!m) return EDEV_ERR_INVAL;
    
    int r = mpu6050_update_bits(m, MPU6050_REG_PWR_MGMT_1, MPU6050_PWR1_CYCLE, 0);
    
    if (r != EDEV_OK) return r;
    if (m->chip == MPU6050_CHIP_MPU6500) {

        r = edev_i2c_dev_write_reg(&m->dev, MPU6500_REG_ACCEL_CONFIG2, 0);
        if (r != EDEV_OK) return r;
    }

    r = mpu6050_standby(m, 0);                 /* all axes back on */
   
    if (r != EDEV_OK) return r;

    return mpu6050_temp_enable(m, true);
}

/* Average n readings with the current settings. Output in raw counts. */
static int avg_raw(mpu6050_t *m, int n, float acc[3], float gyr[3]) {

    int32_t sa[3] = {0}, sg[3] = {0};
    
    for (int i = 0; i < n; i++) {
        mpu6050_raw_t r;
        int e = mpu6050_read_raw(m, &r);
    
        if (e != EDEV_OK) return e;
    
        sa[0] += r.ax; sa[1] += r.ay; sa[2] += r.az;
        sg[0] += r.gx; sg[1] += r.gy; sg[2] += r.gz;
        edev_delay_ms(5);
    }
    
    for (int k = 0; k < 3; k++) { acc[k] = (float)sa[k] / n; gyr[k] = (float)sg[k] / n; }
    return EDEV_OK;
}

int mpu6050_self_test(mpu6050_t *m, mpu6050_selftest_t *res) {

    if (!m || !res) return EDEV_ERR_INVAL;

    /* Self-test needs gyro +-250 dps and accel +-8 g. Save and restore settings. */
    mpu6050_accel_range_t sav_a = m->accel_range;
    mpu6050_gyro_range_t  sav_g = m->gyro_range;
    mpu6050_raw_t         sav_b = m->bias;
    mpu6050_clear_bias(m);

    int r = mpu6050_set_gyro_range(m, MPU6050_GYRO_250DPS);
    
    if (r == EDEV_OK) r = mpu6050_set_accel_range(m, MPU6050_ACCEL_8G);
    if (r != EDEV_OK) return r;
    
    edev_delay_ms(50);

    float a_off[3], g_off[3], a_on[3], g_on[3];
    r = avg_raw(m, 100, a_off, g_off);                         /* self-test off */
    
    if (r != EDEV_OK) return r;

    mpu6050_update_bits(m, MPU6050_REG_GYRO_CONFIG,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z);
    mpu6050_update_bits(m, MPU6050_REG_ACCEL_CONFIG,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z);
    edev_delay_ms(250);
    r = avg_raw(m, 100, a_on, g_on);                           /* self-test on */

    mpu6050_update_bits(m, MPU6050_REG_GYRO_CONFIG,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z, 0);
    mpu6050_update_bits(m, MPU6050_REG_ACCEL_CONFIG,
                        MPU6050_SELFTEST_X | MPU6050_SELFTEST_Y | MPU6050_SELFTEST_Z, 0);
    
                        if (r != EDEV_OK) return r;

    /* Self-test response (STR) = on - off, in raw counts. */
    float a_str[3], g_str[3];
    
    for (int k = 0; k < 3; k++) { a_str[k] = a_on[k] - a_off[k]; g_str[k] = g_on[k] - g_off[k]; }

        for (int k = 0; k < 3; k++) {
        
            res->accel_response[k] = a_str[k] / 4096.0f;     /* 8 g range: 4096 LSB per g */    
            res->gyro_response[k]  = g_str[k] / 131.0f;      /* 250 dps range: 131 LSB per dps */
            res->accel_ok[k] = res->gyro_ok[k] = false;
            res->accel_change_pct[k] = res->gyro_change_pct[k] = 0.0f;
    }
    
    res->verdict_valid = false;

    /* Factory comparison only for a genuine MPU6050 */
    if (m->chip == MPU6050_CHIP_MPU6050) {
        
        uint8_t st[4];
        
        if (edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_SELF_TEST_X, st, 4) == EDEV_OK) {
            
            for (int k = 0; k < 3; k++) {
                
                uint8_t xa = (uint8_t)(((st[k] >> 3) & 0x1C) | ((st[3] >> (4 - 2 * k)) & 0x03));
                uint8_t xg = (uint8_t)(st[k] & 0x1F);
                float a_ft = (xa == 0) ? 0.0f
                           : 4096.0f * 0.34f * powf(0.92f / 0.34f, ((float)xa - 1.0f) / 30.0f);
                float g_ft = (xg == 0) ? 0.0f
                           : 25.0f * 131.0f * powf(1.046f, (float)xg - 1.0f);
                if (k == 1) g_ft = -g_ft;

                if (a_ft != 0.0f) {
                    
                    res->accel_change_pct[k] = (a_str[k] - a_ft) / a_ft * 100.0f;
                    res->accel_ok[k] = fabsf(res->accel_change_pct[k]) <= 14.0f;
                }

                if (g_ft != 0.0f) {
                    
                    res->gyro_change_pct[k] = (g_str[k] - g_ft) / g_ft * 100.0f;
                    res->gyro_ok[k] = fabsf(res->gyro_change_pct[k]) <= 14.0f;
                }
            }

            res->verdict_valid = true;
        }
    }

    mpu6050_set_accel_range(m, sav_a);
    mpu6050_set_gyro_range(m, sav_g);
    m->bias = sav_b;
    return EDEV_OK;
}

int mpu6050_bypass(mpu6050_t *m, bool enable) {

    if (!m) return EDEV_ERR_INVAL;

    int r;
    
    if (enable) {
    
        /* master off first, then connect the buses */
        r = mpu6050_update_bits(m, MPU6050_REG_USER_CTRL, MPU6050_USER_I2C_MST_EN, 0);
        if (r != EDEV_OK) return r;
        edev_delay_ms(5);
    }
    
    return mpu6050_update_bits(m, MPU6050_REG_INT_PIN_CFG, MPU6050_I2C_BYPASS_EN,
                               enable ? MPU6050_I2C_BYPASS_EN : 0);
}

int mpu6050_aux_read_setup(mpu6050_t *m, uint8_t addr, uint8_t reg, uint8_t len) {

    if (!m || len == 0 || len > 15 || addr > 0x7F) return EDEV_ERR_INVAL;

    int r = mpu6050_bypass(m, false);                         /* buses separate */
    
    if (r != EDEV_OK) return r;

    r = mpu6050_update_bits(m, MPU6050_REG_I2C_MST_CTRL,
                            MPU6050_MST_CLK_MASK | MPU6050_MST_P_NSR, 13 | MPU6050_MST_P_NSR);
    
    if (r != EDEV_OK) return r;

    r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_I2C_SLV0_ADDR, (uint8_t)(MPU6050_SLV_READ | addr));

    if (r != EDEV_OK) return r;
    r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_I2C_SLV0_REG, reg);

    if (r != EDEV_OK) return r;
    r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_I2C_SLV0_CTRL, (uint8_t)(MPU6050_SLV_EN | len));

    if (r != EDEV_OK) return r;

    return mpu6050_update_bits(m, MPU6050_REG_USER_CTRL,
                               MPU6050_USER_I2C_MST_EN, MPU6050_USER_I2C_MST_EN);
}

int mpu6050_aux_disable(mpu6050_t *m) {

    if (!m) return EDEV_ERR_INVAL;
    
    int r = edev_i2c_dev_write_reg(&m->dev, MPU6050_REG_I2C_SLV0_CTRL, 0);
    
    if (r != EDEV_OK) return r;
    
    return mpu6050_update_bits(m, MPU6050_REG_USER_CTRL, MPU6050_USER_I2C_MST_EN, 0);
}

int mpu6050_aux_read_data(mpu6050_t *m, uint8_t *buf, uint8_t len) {

    if (!m || !buf || len == 0 || len > 24) return EDEV_ERR_INVAL;
    
    return edev_i2c_dev_read_regs(&m->dev, MPU6050_REG_EXT_SENS_DATA_00, buf, len);
}