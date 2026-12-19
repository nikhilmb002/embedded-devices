#include "edev_generated_ads1115.h"
#include "test.h"

typedef struct {
    unsigned writes;
    unsigned reads;
    bool ready;
} fixture_t;

static int write_bus(edev_i2c_bus_t *bus, uint8_t addr, const uint8_t *data,
                     size_t len, bool nostop)
{
    fixture_t *fixture = bus->ctx;
    CHECK(addr == 0x48);
    switch (fixture->writes++) {
        case 0:
            CHECK(!nostop && len == 3);
            if (len == 3) CHECK(data[0] == 0x01 && data[1] == 0xC5 && data[2] == 0x83);
            break;
        case 1:
            CHECK(nostop && len == 1 && data[0] == 0x01);
            break;
        case 2:
            CHECK(nostop && len == 1 && data[0] == 0x00);
            break;
        default:
            CHECK(false);
            return EDEV_ERR_INVAL;
    }
    return EDEV_OK;
}

static int read_bus(edev_i2c_bus_t *bus, uint8_t addr, uint8_t *data,
                    size_t len, bool nostop)
{
    fixture_t *fixture = bus->ctx;
    CHECK(addr == 0x48 && !nostop && len == 2);
    if (len != 2) return EDEV_ERR_INVAL;
    if (fixture->reads++ == 0) {
        CHECK(fixture->writes == 2);
        data[0] = fixture->ready ? 0xC5 : 0x45;
        data[1] = 0x83;
    } else {
        CHECK(fixture->writes == 3);
        data[0] = 0xFF;
        data[1] = 0x80;
    }
    return EDEV_OK;
}

int main(void)
{
    const edev_i2c_ops_t ops = { .write = write_bus, .read = read_bus };
    fixture_t fixture = { .ready = true };
    edev_i2c_bus_t bus = { .ops = &ops, .ctx = &fixture };
    edev_i2c_dev_t dev;
    edev_i2c_dev_init(&dev, &bus, 0x48);

    int16_t raw = 0;
    CHECK(edev_generated_ads1115_read(&dev, 0, &raw) == EDEV_OK);
    CHECK(raw == -128);
    CHECK(fixture.writes == 3 && fixture.reads == 2);

    fixture = (fixture_t){ .ready = false };
    raw = 123;
    CHECK(edev_generated_ads1115_read(&dev, 0, &raw) == EDEV_ERR_TIMEOUT);
    CHECK(raw == 123);
    CHECK(fixture.writes == 2 && fixture.reads == 1);

    return TEST_SUMMARY();
}
