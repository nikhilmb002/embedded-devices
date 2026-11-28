#include "test.h"
#include <math.h>
#include "edev/backends/host_mock/i2c_mock.h"
#include "edev/drivers/sensor/mpu6050.h"

static edev_i2c_bus_t bus;
static i2c_mock_t     mock;
static mpu6050_t      imu;

static void put16(uint8_t reg, int16_t v)
{
    mock.regs[reg]     = (uint8_t)((uint16_t)v >> 8);
    mock.regs[reg + 1] = (uint8_t)((uint16_t)v & 0xFF);
}

static int near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

int main(void)
{
    /* ---- init with a genuine MPU6050 (WHO_AM_I 0x68) ---- */
    i2c_mock_init(&bus, &mock);
    mock.regs[MPU6050_REG_WHO_AM_I] = 0x68;
    CHECK(mpu6050_init(&imu, &bus, 0x68) == EDEV_OK);
    CHECK(imu.chip == MPU6050_CHIP_MPU6050);
    CHECK(mock.regs[MPU6050_REG_PWR_MGMT_1] == 0x01);   /* awake, PLL clock */

    /* ---- clone detection ---- */
    i2c_mock_init(&bus, &mock);
    mock.regs[MPU6050_REG_WHO_AM_I] = 0x70;
    CHECK(mpu6050_init(&imu, &bus, 0x68) == EDEV_OK);
    CHECK(imu.chip == MPU6050_CHIP_MPU6500);

    /* ---- back to a genuine chip for the rest ---- */
    i2c_mock_init(&bus, &mock);
    mock.regs[MPU6050_REG_WHO_AM_I] = 0x68;
    mpu6050_init(&imu, &bus, 0x68);

    /* ---- configuration writes land in the right bits ---- */
    CHECK(mpu6050_set_accel_range(&imu, MPU6050_ACCEL_8G) == EDEV_OK);
    CHECK(mock.regs[MPU6050_REG_ACCEL_CONFIG] == 0x10);
    CHECK(mpu6050_set_gyro_range(&imu, MPU6050_GYRO_1000DPS) == EDEV_OK);
    CHECK(mock.regs[MPU6050_REG_GYRO_CONFIG] == 0x10);
    CHECK(mpu6050_set_dlpf(&imu, MPU6050_DLPF_44HZ) == EDEV_OK);
    CHECK(mock.regs[MPU6050_REG_CONFIG] == 0x03);
    CHECK(mpu6050_set_sample_rate(&imu, 100) == EDEV_OK);
    CHECK(mock.regs[MPU6050_REG_SMPLRT_DIV] == 9);
    CHECK(mpu6050_set_sample_rate(&imu, 0) == EDEV_ERR_INVAL);

    /* ---- burst read and scaling (reset to 2 g / 250 dps first) ---- */
    mpu6050_set_accel_range(&imu, MPU6050_ACCEL_2G);
    mpu6050_set_gyro_range(&imu, MPU6050_GYRO_250DPS);
    put16(MPU6050_REG_ACCEL_XOUT_H,     0);
    put16(MPU6050_REG_ACCEL_XOUT_H + 2, 0);
    put16(MPU6050_REG_ACCEL_XOUT_H + 4, 16384);      /* 1 g */
    put16(MPU6050_REG_TEMP_OUT_H,       0);
    put16(MPU6050_REG_GYRO_XOUT_H,      131);        /* 1 dps */
    put16(MPU6050_REG_GYRO_XOUT_H + 2, -131);
    put16(MPU6050_REG_GYRO_XOUT_H + 4, 0);

    mpu6050_data_t d;
    CHECK(mpu6050_read(&imu, &d) == EDEV_OK);
    CHECK(near(d.az, 1.0f, 0.001f));
    CHECK(near(d.ax, 0.0f, 0.001f));
    CHECK(near(d.gx, 1.0f, 0.01f));
    CHECK(near(d.gy, -1.0f, 0.01f));
    CHECK(near(d.temp_c, 36.53f, 0.01f));            /* MPU6050 formula at raw 0 */

    /* negative values are sign-extended correctly */
    put16(MPU6050_REG_ACCEL_XOUT_H, -16384);
    CHECK(mpu6050_read(&imu, &d) == EDEV_OK);
    CHECK(near(d.ax, -1.0f, 0.001f));

    /* ---- range change changes the divisor ---- */
    mpu6050_set_accel_range(&imu, MPU6050_ACCEL_8G);
    put16(MPU6050_REG_ACCEL_XOUT_H, 4096);           /* 1 g at 8 g range */
    CHECK(mpu6050_read(&imu, &d) == EDEV_OK);
    CHECK(near(d.ax, 1.0f, 0.001f));
    mpu6050_set_accel_range(&imu, MPU6050_ACCEL_2G);

    /* ---- MPU6500 temperature formula ---- */
    imu.chip = MPU6050_CHIP_MPU6500;
    put16(MPU6050_REG_TEMP_OUT_H, 0);
    CHECK(mpu6050_read(&imu, &d) == EDEV_OK);
    CHECK(near(d.temp_c, 21.0f, 0.01f));
    imu.chip = MPU6050_CHIP_MPU6050;

    /* ---- calibration removes a gyro offset and 1 g of Z when level ---- */
    put16(MPU6050_REG_ACCEL_XOUT_H,     0);
    put16(MPU6050_REG_ACCEL_XOUT_H + 4, 16384);
    put16(MPU6050_REG_GYRO_XOUT_H,      262);        /* 2 dps offset on X */
    CHECK(mpu6050_calibrate(&imu, 10, true) == EDEV_OK);
    CHECK(mpu6050_read(&imu, &d) == EDEV_OK);
    CHECK(near(d.gx, 0.0f, 0.01f));
    CHECK(near(d.az, 1.0f, 0.001f));                 /* bias removes only the error, 1 g stays */
    mpu6050_clear_bias(&imu);

    /* ---- chip-specific features report NOSUPPORT on a clone ---- */
    imu.chip = MPU6050_CHIP_MPU6500;
    CHECK(mpu6050_freefall_config(&imu, 10, 2) == EDEV_ERR_NOSUPPORT);
    CHECK(mpu6050_zeromotion_config(&imu, 10, 2) == EDEV_ERR_NOSUPPORT);
    imu.chip = MPU6050_CHIP_MPU6050;
    CHECK(mpu6050_freefall_config(&imu, 10, 2) == EDEV_OK);

    /* ---- argument checks ---- */
    CHECK(mpu6050_read(&imu, NULL) == EDEV_ERR_INVAL);
    CHECK(mpu6050_read(NULL, &d) == EDEV_ERR_INVAL);
    CHECK(mpu6050_aux_read_setup(&imu, 0x0C, 0x03, 0) == EDEV_ERR_INVAL);

    /* ---- a bus failure is reported, not hidden ---- */
    mock.fail_next = true;
    CHECK(mpu6050_read(&imu, &d) == EDEV_ERR_NACK);

    return TEST_SUMMARY();
}