#include "ads1115_sample.h"
#include "edev/drivers/adc/ads1115.h"

int ads1115_trace_sample(edev_i2c_bus_t *bus, int16_t *counts)
{
    if (!counts) return EDEV_ERR_INVAL;

    ads1115_t adc;
    int result = ads1115_init(&adc, bus, ADS1115_ADDR_GND);
    if (result != EDEV_OK) return result;
    result = ads1115_configure(&adc, ADS1115_MUX_SINGLE_0, ADS1115_PGA_2_048V,
                              ADS1115_DR_128SPS, ADS1115_MODE_SINGLE);
    if (result != EDEV_OK) return result;
    result = ads1115_trigger(&adc);
    if (result != EDEV_OK) return result;
    result = ads1115_wait_ready(&adc, ADS1115_TRACE_POLL_MS);
    if (result != EDEV_OK) return result;
    return ads1115_read_raw(&adc, counts);
}
