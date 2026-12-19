#include "edev/drivers/sensor/tmp117.h"

/* TI SNOSD82D sections 7.6.2 and 7.6.11. */
#define TMP117_REG_TEMPERATURE 0x00
#define TMP117_REG_DEVICE_ID 0x0F
#define TMP117_DEVICE_ID 0x0117
#define TMP117_DEVICE_ID_MASK 0x0FFF
#define TMP117_TEMPERATURE_AT_RESET 0x8000

static int read_word(edev_i2c_dev_t *dev, uint8_t reg, uint16_t *word)
{
    uint8_t data[2];
    int result = edev_i2c_dev_read_regs(dev, reg, data, sizeof data);
    if (result == EDEV_OK) *word = ((uint16_t)data[0] << 8) | data[1];
    return result;
}

int tmp117_init(tmp117_t *sensor, edev_i2c_bus_t *bus, uint8_t address)
{
    if (!sensor || !bus || address < 0x48 || address > 0x4B) return EDEV_ERR_INVAL;

    edev_i2c_dev_t dev;
    edev_i2c_dev_init(&dev, bus, address);

    uint16_t id;
    int result = read_word(&dev, TMP117_REG_DEVICE_ID, &id);
    if (result != EDEV_OK) return result;
    if ((id & TMP117_DEVICE_ID_MASK) != TMP117_DEVICE_ID) return EDEV_ERR_IO;

    sensor->dev = dev;
    return EDEV_OK;
}

int tmp117_read_celsius(tmp117_t *sensor, float *celsius)
{
    if (!sensor || !celsius) return EDEV_ERR_INVAL;

    uint16_t word;
    int result = read_word(&sensor->dev, TMP117_REG_TEMPERATURE, &word);
    if (result != EDEV_OK) return result;
    if (word == TMP117_TEMPERATURE_AT_RESET) return EDEV_ERR_IO;

    const int32_t counts = (word & 0x8000u) ? (int32_t)word - 65536 : word;
    *celsius = counts / 128.0f;
    return EDEV_OK;
}
