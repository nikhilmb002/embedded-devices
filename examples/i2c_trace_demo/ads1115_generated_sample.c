#include "ads1115_sample.h"
#include "edev_generated_ads1115.h"

int ads1115_generated_sample(edev_i2c_bus_t *bus, int16_t *counts)
{
    if (!counts) return EDEV_ERR_INVAL;
    edev_i2c_dev_t device;
    edev_i2c_dev_init(&device, bus, EDEV_GENERATED_ADS1115_ADDRESS);
    int64_t raw;
    const int result = edev_generated_ads1115_read(&device, ADS1115_TRACE_POLL_MS, &raw);
    if (result == EDEV_OK) *counts = (int16_t)raw;
    return result;
}
