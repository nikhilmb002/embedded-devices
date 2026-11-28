#include "test.h"
#include "edev/backends/host_mock/i2c_mock.h"
#include "edev/drivers/display/ssd1306.h"

static edev_i2c_bus_t bus;
static i2c_mock_t     mock;
static ssd1306_t      oled;

int main(void) {

    i2c_mock_init(&bus, &mock);
    CHECK(ssd1306_init(&oled, &bus, 0x3C) == EDEV_OK);

    /* init sends commands to 0x3C with control byte 0x00, display off first, on last */
    CHECK(mock.n_writes >= 1);
    CHECK(mock.log[0].addr == 0x3C);
    CHECK(mock.log[0].data[0] == 0x00);
    CHECK(mock.log[0].data[1] == 0xAE);

    /* pixel (3, 10): byte 3 + (10/8)*128 = 131, bit 10%8 = 2 */
    ssd1306_set_pixel(&oled, 3, 10, true);
    CHECK(oled.buf[1 + 131] == 0x04);
    CHECK((oled.dirty & (1u << 1)) != 0);

    /* out-of-range pixel is ignored */
    ssd1306_set_pixel(&oled, 200, 10, true);
    ssd1306_set_pixel(&oled, 3, -1, true);

    /* flush sends a 1025-byte data transfer starting with 0x40 */
    mock.n_writes = 0;
    CHECK(ssd1306_flush(&oled) == EDEV_OK);
        CHECK(mock.log[mock.n_writes - 1].len == 1025);
    CHECK(mock.log[mock.n_writes - 1].data[0] == 0x40);
    CHECK(oled.dirty == 0);

    /* nothing changed: flush_dirty sends nothing */
    mock.n_writes = 0;
    CHECK(ssd1306_flush_dirty(&oled) == EDEV_OK);
    CHECK(mock.n_writes == 0);

    /* error path: a NACK is reported, not hidden */
    mock.fail_next = true;
    CHECK(ssd1306_flush(&oled) == EDEV_ERR_NACK);

    return TEST_SUMMARY();
}