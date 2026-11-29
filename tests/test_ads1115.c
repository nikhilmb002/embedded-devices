#include "test.h"
#include "edev/backends/host_mock/i2c_mock.h"
#include "edev/drivers/adc/ads1115.h"

static edev_i2c_bus_t bus;
static i2c_mock_t     mock;
static ads1115_t      adc;

int main(void) {
    i2c_mock_init(&bus, &mock);
    mock.regs[ADS1115_REG_CONFIG]     = 0x80;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;

    CHECK(ads1115_init(&adc, &bus, ADS1115_ADDR_GND) == EDEV_OK);
    CHECK(ads1115_init(NULL, &bus, ADS1115_ADDR_GND) == EDEV_ERR_INVAL);

    /* configure caches values */
    CHECK(ads1115_configure(&adc, ADS1115_MUX_SINGLE_1, ADS1115_PGA_4_096V,
                            ADS1115_DR_250SPS, ADS1115_MODE_SINGLE) == EDEV_OK);
    uint16_t cfg = 0;
    /* read_config returns whatever mock has */
    mock.regs[ADS1115_REG_CONFIG]     = 0x84;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x80;
    CHECK(ads1115_read_config(&adc, &cfg) == EDEV_OK);
    CHECK(cfg == 0x8480);

    /* trigger writes config with OS bit set */
    CHECK(ads1115_trigger(&adc) == EDEV_OK);

    /* wait_ready sees OS=1 */
    mock.regs[ADS1115_REG_CONFIG]     = 0x80;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;
    CHECK(ads1115_wait_ready(&adc, 10) == EDEV_OK);

    /* read raw conversion */
    mock.regs[ADS1115_REG_CONVERSION]     = 0x12;
    mock.regs[ADS1115_REG_CONVERSION + 1] = 0x34;
    int16_t raw = 0;
    CHECK(ads1115_read_raw(&adc, &raw) == EDEV_OK);
    CHECK(raw == 0x1234);

    /* read_channel convenience */
    mock.regs[ADS1115_REG_CONFIG]     = 0x80;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;
    mock.regs[ADS1115_REG_CONVERSION]     = 0xAB;
    mock.regs[ADS1115_REG_CONVERSION + 1] = 0xCD;
    CHECK(ads1115_read_channel(&adc, ADS1115_MUX_SINGLE_2, ADS1115_PGA_2_048V,
                               ADS1115_DR_128SPS, &raw) == EDEV_OK);
    CHECK(raw == (int16_t)0xABCD);

    /* thresholds */
    CHECK(ads1115_set_thresholds(&adc, -100, 200) == EDEV_OK);

    /* bus failure reported */
    mock.fail_next = true;
    CHECK(ads1115_read_raw(&adc, &raw) == EDEV_ERR_NACK);

    /* arg checks */
    CHECK(ads1115_read_raw(NULL, &raw) == EDEV_ERR_INVAL);
    CHECK(ads1115_read_raw(&adc, NULL) == EDEV_ERR_INVAL);

    return TEST_SUMMARY();
}