# Pico 2 (RP2350) to W25Q32 (SPI flash)

| Pico pin | W25Q32 pin | Notes |
|---|---|---|
| GP18 | CLK / SCK / SCLK | SPI clock |
| GP19 | DI / MOSI / SI / SDI | Pico TX -> module DI |
| GP16 | DO / MISO / SO / SDO | Pico RX <- module DO |
| GP17 | /CS / CSn / SS / NSS | chip select, active low |
| 3V3 | VCC | 3.3 V only |
| GND | GND | common ground |

Tie `WP` (/WP) and `HOLD` (/HOLD) to 3V3 (or leave the module's pull-ups).
Do not connect 5 V.

Pin-name warning: vendors label the same pins differently. A module's "DO"
connects to the Pico's **MISO/RX** pin and "DI" to the Pico's **MOSI/TX**
pin (not DO-to-DO). MOSI = DI/SI/SDI/IO0/DIN, MISO = DO/SO/SDO/IO1/DOUT.