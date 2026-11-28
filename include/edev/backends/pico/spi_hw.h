#ifndef EDEV_PICO_SPI_HW_H
#define EDEV_PICO_SPI_HW_H

#include <stdint.h>
#include <stdbool.h>
#include "edev/bus/bus_spi.h"
#include "hardware/spi.h"

/*
 * Pin naming aliases (vendors label the same pins differently):
 *   MOSI = DI / SI / SDI / IO0 / DIN   (Pico TX pin)
 *   MISO = DO / SO / SDO / IO1 / DOUT  (Pico RX pin)
 *   SCK  = CLK / SCLK
 *   CS   = /CS / CSn / SS / NSS
 *
 * A module's "DO" connects to the Pico's MISO/RX pin and "DI" to MOSI/TX.
 * Do not connect DO-to-DO.
 */
typedef struct {
    uint sck;    /* SCK / CLK / SCLK */
    uint mosi;   /* MOSI / DI / SI / SDI / IO0 / DIN  (Pico TX) */
    uint miso;   /* MISO / DO / SO / SDO / IO1 / DOUT (Pico RX) */
    uint cs;     /* CS / /CS / CSn / SS / NSS */
} edev_pico_spi_pins_t;

/*
 * Initialise a Pico hardware SPI bus.
 *   inst   : spi0 or spi1
 *   pins   : SCK/MOSI/MISO/CS GPIO numbers
 *   hz     : clock speed, e.g. 1000000, 10000000, 20000000
 *   mode   : SPI mode 0..3
 *   msb_first : true for MSB-first (W25Q32 and most flashes)
 */
int edev_pico_spi_init(edev_spi_bus_t *bus, spi_inst_t *inst,
                       const edev_pico_spi_pins_t *pins,
                       uint32_t hz, uint8_t mode, bool msb_first);

#endif /* EDEV_PICO_SPI_HW_H */