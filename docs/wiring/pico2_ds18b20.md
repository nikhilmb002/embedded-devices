# Pico 2 (RP2350) to DS18B20 (1-Wire temperature sensor)

| Pico pin | DS18B20 pin | Notes |
|---|---|---|
| GP15 | DQ | 1-Wire data; 4.7 kOhm pull-up to 3V3 |
| 3V3 | VDD | 3.3 V (recommended external power) |
| GND | GND | common ground |

Most DS18B20 packages use these pin names. A waterproof cable often uses
red = VDD, black = GND and yellow/white = DQ.

The data line is open-drain and needs a pull-up resistor. With one sensor,
4.7 kOhm between DQ and 3V3 is typical. Any value from about 1 kOhm to 10 kOhm
works for short wiring; long cables may need a lower value (for example
2.2 kOhm). Many breakout modules already include the resistor, so check before
adding another. Use an oscilloscope if readings are unreliable.

## Multiple sensors

Several DS18B20s can share the same DQ, VDD and GND pins with one pull-up
resistor. Use `ds18b20_search_next()` to enumerate their ROM addresses, then
pass each ROM to `ds18b20_init()`.

## Parasite power

The DS18B20 can also run with VDD tied to GND (parasite power). This needs a
strong pull-up during temperature conversion and is less reliable on long
cables. Prefer the 3-wire connection above.

## Debug UART (optional)

FT232RL RX to GP0 (pin 1), TX to GP1 (pin 2), GND to any Pico GND. Set the
FT232RL to 3.3 V and use 115200 baud.

All devices must share a common ground.
