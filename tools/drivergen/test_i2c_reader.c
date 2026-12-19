#include "edev_generated_ads1115.h"
#include "edev_generated_lm75b.h"
#include "test.h"

typedef struct {
    bool read;
    bool nostop;
    uint8_t bytes[3];
    size_t len;
    int result;
} transfer_t;

typedef struct {
    const transfer_t *transfers;
    size_t count;
    size_t next;
} fixture_t;

static const transfer_t *expect_transfer(edev_i2c_bus_t *bus, uint8_t addr,
                                        bool read, size_t len, bool nostop)
{
    fixture_t *fixture = bus->ctx;
    CHECK(addr == 0x48);
    CHECK(fixture->next < fixture->count);
    if (fixture->next >= fixture->count) return NULL;

    const transfer_t *transfer = &fixture->transfers[fixture->next++];
    CHECK(transfer->read == read);
    CHECK(transfer->nostop == nostop);
    CHECK(transfer->len == len);
    return transfer->len == len ? transfer : NULL;
}

static int write_bus(edev_i2c_bus_t *bus, uint8_t addr, const uint8_t *data,
                     size_t len, bool nostop)
{
    const transfer_t *transfer = expect_transfer(bus, addr, false, len, nostop);
    if (!transfer) return EDEV_ERR_IO;
    for (size_t i = 0; i < len; ++i) CHECK(data[i] == transfer->bytes[i]);
    return transfer->result;
}

static int read_bus(edev_i2c_bus_t *bus, uint8_t addr, uint8_t *data,
                    size_t len, bool nostop)
{
    const transfer_t *transfer = expect_transfer(bus, addr, true, len, nostop);
    if (!transfer) return EDEV_ERR_IO;
    if (transfer->result == EDEV_OK) {
        for (size_t i = 0; i < len; ++i) data[i] = transfer->bytes[i];
    }
    return transfer->result;
}

int main(void)
{
    /* Independent transactions from TI SBAS444E, sections 8.1.2 and 8.1.3. */
    const transfer_t adc[] = {
        {false, false, {0x01, 0xC5, 0x83}, 3, EDEV_OK},
        {false, true, {0x01}, 1, EDEV_OK},
        {true, false, {0x45, 0x83}, 2, EDEV_OK},
        {false, true, {0x01}, 1, EDEV_OK},
        {true, false, {0xC5, 0x83}, 2, EDEV_OK},
        {false, true, {0x00}, 1, EDEV_OK},
        {true, false, {0xFF, 0x80}, 2, EDEV_OK},
    };
    /* NXP LM75B rev. 6.1 sections 7.4.3 and 7.10: -0.125 and +25 degC. */
    const transfer_t temp[] = {
        {false, true, {0x00}, 1, EDEV_OK},
        {true, false, {0xFF, 0xE0}, 2, EDEV_OK},
        {false, true, {0x00}, 1, EDEV_OK},
        {true, false, {0x19, 0x00}, 2, EDEV_OK},
        {false, true, {0x00}, 1, EDEV_ERR_NACK},
    };

    const edev_i2c_ops_t ops = { .write = write_bus, .read = read_bus };
    fixture_t fixture = {adc, sizeof adc / sizeof adc[0], 0};
    edev_i2c_bus_t bus = { .ops = &ops, .ctx = &fixture };
    edev_i2c_dev_t dev;
    int64_t raw = 0;

    edev_i2c_dev_init(&dev, &bus, EDEV_GENERATED_ADS1115_ADDRESS);
    CHECK(edev_generated_ads1115_read(&dev, 1, &raw) == EDEV_OK);
    CHECK(raw == -128);
    CHECK(edev_generated_ads1115_scale(raw) == -0.008);
    CHECK(fixture.next == fixture.count);

    fixture = (fixture_t){adc, 3, 0};
    CHECK(edev_generated_ads1115_read(&dev, 0, &raw) == EDEV_ERR_TIMEOUT);
    CHECK(raw == -128);
    CHECK(fixture.next == fixture.count);

    fixture = (fixture_t){temp, sizeof temp / sizeof temp[0], 0};
    edev_i2c_dev_init(&dev, &bus, EDEV_GENERATED_LM75B_ADDRESS);
    CHECK(edev_generated_lm75b_read(&dev, 0, &raw) == EDEV_OK);
    CHECK(raw == -1);
    CHECK(edev_generated_lm75b_scale(raw) == -0.125);
    CHECK(edev_generated_lm75b_read(&dev, 0, &raw) == EDEV_OK);
    CHECK(raw == 200);
    CHECK(edev_generated_lm75b_scale(raw) == 25.0);
    CHECK(edev_generated_lm75b_read(&dev, 0, &raw) == EDEV_ERR_NACK);
    CHECK(raw == 200);
    CHECK(fixture.next == fixture.count);

    return TEST_SUMMARY();
}
