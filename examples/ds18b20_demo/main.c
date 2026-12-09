#include <stdio.h>
#include "pico/stdlib.h"
#include "edev/edev_delay.h"
#include "edev/backends/pico/onewire_gpio.h"
#include "edev/drivers/sensor/ds18b20.h"

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    /* DS18B20 conversion waits use edev_delay_ms(). */
    edev_set_delay_fn(sleep_ms);

    edev_onewire_bus_t bus;
    edev_pico_onewire_gpio_t onewire;
    edev_pico_onewire_gpio_init(&bus, &onewire, 15);   /* GP15 = DQ */

    ds18b20_t sensor;
    if (ds18b20_init(&sensor, &bus, NULL) != EDEV_OK) {
        printf("DS18B20 init failed\n");
        return 1;
    }

    uint8_t rom[8];
    if (ds18b20_read_rom(&sensor, rom) == EDEV_OK) {
        printf("ROM:");
        for (int i = 0; i < 8; i++) printf(" %02X", rom[i]);
        printf("\n");
    }

    ds18b20_set_resolution(&sensor, DS18B20_RES_12BIT);

    while (true) {
        float celsius;
        if (ds18b20_read_temperature(&sensor, &celsius) == EDEV_OK)
            printf("%.4f C\n", celsius);
        else
            printf("DS18B20 read failed\n");

        sleep_ms(1000);
    }
    return 0;
}
