# Wiring: Raspberry Pi Pico 2 + MPU6050 (I2C)

| MPU6050 (GY-521 module) | Pico 2 |
|---|---|
| VCC | 3V3(OUT), pin 36 |
| GND | GND, pin 38 |
| SDA | GP4, pin 6 |
| SCL | GP5, pin 7 |
| AD0 | GND (address 0x68; 3V3 gives 0x69) |
| INT | not connected (optional: any free GPIO for the interrupt features) |
| XDA, XCL | not connected (auxiliary I2C master, not used) |

The MPU6050 shares the I2C0 bus with an SSD1306 OLED (address 0x3C):
connect both SDA pins to GP4 and both SCL pins to GP5. The two addresses do
not conflict. Most breakout boards already have I2C pull-ups, so one set is
enough.

Debug UART (optional): FT232RL RX to GP0 (pin 1), TX to GP1 (pin 2),
GND to any Pico GND. Set the FT232RL to 3.3 V. Use 115200 baud.

All devices must share a common ground.