# Pico 2 (RP2350) to ADS1115 (I2C ADC)

| Pico pin | ADS1115 pin | Notes |
|---|---|---|
| GP4 | SDA | I2C data |
| GP5 | SCL | I2C clock |
| 3V3 | VDD | 3.3 V |
| GND | GND | common ground |
| GND | ADDR | address 0x48 (VDD=0x49, SDA=0x4A, SCL=0x4B) |
| — | AIN0–AIN3 | analog inputs, 0..VDD, within PGA range |
| — | ALERT/RDY | optional comparator output (open-drain) |