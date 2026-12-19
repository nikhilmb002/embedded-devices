#include "edev/backends/host_mock/i2c_mock.h"
#include "edev/drivers/sensor/tmp117.h"
#include "test.h"

int main(void)
{
    static i2c_mock_t mock;
    edev_i2c_bus_t bus;
    tmp117_t sensor;
    i2c_mock_init(&bus, &mock);

    CHECK(tmp117_init(&sensor, &bus, 0x47) == EDEV_ERR_INVAL);
    CHECK(tmp117_init(&sensor, &bus, 0x48) == EDEV_ERR_IO);
    mock.regs[0x0F] = 0xA1; /* The high nibble is the revision. */
    mock.regs[0x10] = 0x17;
    CHECK(tmp117_init(&sensor, &bus, 0x48) == EDEV_OK);
    CHECK(mock.log[1].addr == 0x48);
    CHECK(mock.log[1].nostop && mock.log[1].len == 1 && mock.log[1].data[0] == 0x0F);

    float celsius = 0.0f;
    mock.regs[0] = 0x0C;
    mock.regs[1] = 0x80;
    CHECK(tmp117_read_celsius(&sensor, &celsius) == EDEV_OK);
    CHECK(celsius == 25.0f);
    CHECK(mock.log[2].nostop && mock.log[2].len == 1 && mock.log[2].data[0] == 0x00);

    mock.regs[0] = 0xFF;
    mock.regs[1] = 0x80;
    CHECK(tmp117_read_celsius(&sensor, &celsius) == EDEV_OK);
    CHECK(celsius == -1.0f);

    mock.regs[0] = 0x80;
    mock.regs[1] = 0x00;
    CHECK(tmp117_read_celsius(&sensor, &celsius) == EDEV_ERR_IO);
    CHECK(celsius == -1.0f);
    mock.fail_next = true;
    CHECK(tmp117_read_celsius(&sensor, &celsius) == EDEV_ERR_NACK);
    CHECK(celsius == -1.0f);

    return TEST_SUMMARY();
}
