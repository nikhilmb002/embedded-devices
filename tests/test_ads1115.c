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

    /* TI SBAS444E section 8.1.2: AIN0, ±2.048 V, 128 SPS, single shot. */
    CHECK(ads1115_configure(&adc, ADS1115_MUX_SINGLE_0, ADS1115_PGA_2_048V,
                            ADS1115_DR_128SPS, ADS1115_MODE_SINGLE) == EDEV_OK);
    int before_trigger = mock.n_writes;
    CHECK(ads1115_trigger(&adc) == EDEV_OK);
    CHECK(mock.n_writes == before_trigger + 1);
    const mock_write_t *trigger = &mock.log[before_trigger];
    CHECK(trigger->addr == 0x48);
    CHECK(!trigger->nostop);
    CHECK(trigger->len == 3);
    CHECK(trigger->data[0] == 0x01);
    CHECK(trigger->data[1] == 0xC5);
    CHECK(trigger->data[2] == 0x83);

    /* wait_ready sees OS=1 */
    mock.regs[ADS1115_REG_CONFIG]     = 0x80;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;
    CHECK(ads1115_wait_ready(&adc, 10) == EDEV_OK);

    /* read raw conversion */
    mock.regs[ADS1115_REG_CONVERSION]     = 0x12;
    mock.regs[ADS1115_REG_CONVERSION + 1] = 0x34;
    int16_t raw = 0;
    int before_read = mock.n_writes;
    CHECK(ads1115_read_raw(&adc, &raw) == EDEV_OK);
    CHECK(mock.n_writes == before_read + 1);
    CHECK(mock.log[before_read].nostop);
    CHECK(mock.log[before_read].len == 1);
    CHECK(mock.log[before_read].data[0] == 0x00);
    CHECK(raw == 0x1234);

    /* read_channel convenience */
    mock.regs[ADS1115_REG_CONFIG]     = 0x80;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;
    mock.regs[ADS1115_REG_CONVERSION]     = 0xAB;
    mock.regs[ADS1115_REG_CONVERSION + 1] = 0xCD;
    CHECK(ads1115_read_channel(&adc, ADS1115_MUX_SINGLE_2, ADS1115_PGA_2_048V,
                               ADS1115_DR_128SPS, &raw) == EDEV_OK);

    /* thresholds */
    CHECK(ads1115_set_thresholds(&adc, -100, 200) == EDEV_OK);

    /* bus failure reported */
    mock.fail_next = true;
    CHECK(ads1115_read_raw(&adc, &raw) == EDEV_ERR_NACK);

    /* comparator config writes config register */
    CHECK(ads1115_set_comparator(&adc, ADS1115_COMP_TRADITIONAL, ADS1115_COMP_POL_HIGH,
                                 ADS1115_COMP_LATCH, ADS1115_COMP_QUE_2) == EDEV_OK);

    /* continuous mode start writes config (OS=0) */
    mock.regs[ADS1115_REG_CONFIG]     = 0x00;
    mock.regs[ADS1115_REG_CONFIG + 1] = 0x00;
    CHECK(ads1115_start_continuous(&adc, ADS1115_MUX_SINGLE_0, ADS1115_PGA_2_048V,
                                   ADS1115_DR_128SPS) == EDEV_OK);

    /* read_conversion alias */
    mock.regs[ADS1115_REG_CONVERSION]     = 0x56;
    mock.regs[ADS1115_REG_CONVERSION + 1] = 0x78;
    int16_t c_raw = 0;
    CHECK(ads1115_read_conversion(&adc, &c_raw) == EDEV_OK);
    CHECK(c_raw == 0x5678);

    /* arg checks */
    CHECK(ads1115_read_raw(NULL, &raw) == EDEV_ERR_INVAL);
    CHECK(ads1115_read_raw(&adc, NULL) == EDEV_ERR_INVAL);

    return TEST_SUMMARY();
}
