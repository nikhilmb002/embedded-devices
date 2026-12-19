# Wiring and first reading for TMP117 on Pico 2

| TMP117 breakout | Pico 2 |
|---|---|
| V+ | 3V3(OUT) |
| GND | GND |
| SDA | GP4 |
| SCL | GP5 |
| ADD0 | GND for address `0x48` |

Use SDA and SCL pull-ups to 3.3 V. Check whether the breakout already has them.
Select the address configured by the breakout if ADD0 is already strapped.
See the [TI TMP117 datasheet, SNOSD82D](https://www.ti.com/lit/ds/symlink/tmp117.pdf),
especially sections 7.5 and 7.6.

Link `edev_backend_pico` and `edev_tmp117` in a Pico SDK application. Include
`pico/stdlib.h`, `edev/backends/pico/i2c_hw.h`, and
`edev/drivers/sensor/tmp117.h`.

```c
edev_i2c_bus_t bus;
tmp117_t sensor;
float celsius;

int result = edev_pico_i2c_init(&bus, i2c0, 4, 5, 100000);
if (result == EDEV_OK) result = tmp117_init(&sensor, &bus, 0x48);
if (result == EDEV_OK) {
    sleep_ms(1000);
    result = tmp117_read_celsius(&sensor, &celsius);
}
```

With the sensor in its factory default continuous conversion mode, check that
the reading is close to the ambient temperature and rises when the board is
warmed by hand. The host test checks the device ID and signed conversion.
Physical Pico 2 verification is pending.
