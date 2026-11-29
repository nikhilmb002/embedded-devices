#include <stdio.h>
#include "pico/stdlib.h"
#include "edev/backends/pico/spi_hw.h"
#include "edev/drivers/storage/w25q32.h"

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    edev_spi_bus_t bus;
    edev_pico_spi_pins_t pins = {
        .sck  = 18,   /* SCK / CLK / SCLK */
        .mosi = 19,   /* MOSI / DI (Pico TX) */
        .miso = 16,   /* MISO / DO (Pico RX) */
        .cs   = 17,   /* CS / SS */
    };
    edev_pico_spi_init(&bus, spi0, &pins, 1000000, 0, true);

    w25q32_t flash;
    if (w25q32_init(&flash, &bus, pins.cs) != 0) {
        printf("W25Q32 init failed\n");
        return 1;
    }

    uint8_t mfg, type, cap;
    w25q32_read_jedec(&flash, &mfg, &type, &cap);
    printf("JEDEC: %02X %02X %02X\n", mfg, type, cap);

    uint8_t uid[8];
    w25q32_read_unique_id(&flash, uid);
    printf("Unique ID:");
    for (int i = 0; i < 8; i++) printf(" %02X", uid[i]);
    printf("\n");

    /* Erase, write, read back. */
    w25q32_erase_sector(&flash, 0);
    uint8_t data[256];
    for (int i = 0; i < 256; i++) data[i] = (uint8_t)i;
    w25q32_write(&flash, 0, data, 256);

    uint8_t rbuf[256];
    w25q32_read(&flash, 0, rbuf, 256);
    bool ok = true;
    for (int i = 0; i < 256; i++) if (rbuf[i] != (uint8_t)i) { ok = false; break; }
    printf("Read back: %s\n", ok ? "OK" : "MISMATCH");

    while (1) sleep_ms(1000);
    return 0;
}