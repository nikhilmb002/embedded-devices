# Wiring: Raspberry Pi Pico 2 + WS2812 strip or stick (PIO)

Power the Pico off while wiring.

| WS2812 | Pico 2 |
|---|---|
| DIN (data in) | GP16, pin 21, through a 330 ohm resistor |
| 5V (VCC) | VBUS, pin 40 (or an external 5 V supply) |
| GND | GND, pin 23 (any GND pin) |

- Use the DIN end of the strip (follow the arrow). Leave DOUT unconnected.
- The ground of any external supply must be joined to the Pico GND.
- A 100 uF to 470 uF capacitor across the strip's 5V and GND is good practice.
- Current: each LED draws up to about 60 mA at full white. On USB power keep
  the brightness low (the examples use 32). For long strips use an external
  5 V supply.
- The Pico drives 3.3 V data into a 5 V strip. This usually works. If the
  first LED flickers or shows wrong colors, put a 1N4001 diode in series on
  the strip's 5V line, or use a 74AHCT125 level shifter.
- If red and green are swapped, change `WS2812_ORDER_GRB` to
  `WS2812_ORDER_RGB` in `ws2812_init()`.

Debug UART (optional): FT232RL RX to GP0 (pin 1), TX to GP1 (pin 2),
GND to any Pico GND. Set the FT232RL to 3.3 V. Use 115200 baud.

Tested on Pico 2 with `examples/ws2812_demo`.