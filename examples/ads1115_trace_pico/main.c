#include <stdio.h>

#include "pico/stdlib.h"
#include "ads1115_capture.h"
#include "edev/backends/pico/i2c_hw.h"
#include "edev/edev_delay.h"

int main(void)
{
    stdio_init_all();
    edev_set_delay_fn(sleep_ms);
    edev_i2c_bus_t hardware_bus;
    const int ready = edev_pico_i2c_init(&hardware_bus, i2c0, 4, 5, 100000);

    for (;;) {
        const int key = getchar_timeout_us(100000);
        if (key == '?') puts("Press c to capture one ADS1115 sample.");
        if (key != 'c') continue;
        if (ready == EDEV_OK) ads1115_trace_capture(&hardware_bus);
        else printf("Pico I2C initialization failed (%d)\n", ready);
        fflush(stdout);
    }
}
