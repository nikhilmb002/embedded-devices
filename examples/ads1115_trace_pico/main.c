#include <stdio.h>

#include "pico/stdlib.h"
#include "ads1115_sample.h"
#include "edev/backends/pico/i2c_hw.h"
#include "edev/edev_delay.h"
#include "edev/trace/i2c_trace.h"

static void capture(edev_i2c_bus_t *hardware_bus)
{
    static edev_i2c_trace_entry_t entries[ADS1115_TRACE_ENTRIES];
    static uint8_t payload[ADS1115_TRACE_PAYLOAD];
    static uint8_t encoded[ADS1115_TRACE_FILE_CAPACITY];
    static const char hex[] = "0123456789abcdef";
    edev_i2c_trace_t trace;
    edev_i2c_recorder_t recorder;
    edev_i2c_bus_t bus;

    int result = edev_i2c_trace_init(&trace, entries, ADS1115_TRACE_ENTRIES,
                                    payload, sizeof payload);
    if (result == EDEV_OK) result = edev_i2c_record_init(&bus, &recorder, hardware_bus, &trace);
    if (result != EDEV_OK) {
        printf("ADS1115 capture setup failed (%d)\n", result);
        return;
    }

    int16_t counts;
    result = ads1115_trace_sample(&bus, &counts);
    if (result == EDEV_OK) {
        printf("ADS1115 AIN0: %d counts, %.5f V (%u transactions)\n",
               (int)counts, (double)counts / 16000.0, (unsigned)trace.count);
    } else {
        printf("ADS1115 returned %d (%u transactions)\n", result, (unsigned)trace.count);
    }

    size_t length;
    result = edev_i2c_trace_encode(&trace, encoded, sizeof encoded, &length);
    if (result != EDEV_OK) {
        printf("ADS1115 trace export failed (%d)\n", result);
        return;
    }

    /* Use one output path for the marker, payload and newline on Pico USB. */
    for (const char *prefix = "EDEV_EI21="; *prefix; ++prefix) putchar(*prefix);
    for (size_t i = 0; i < length; ++i) {
        putchar(hex[encoded[i] >> 4]);
        putchar(hex[encoded[i] & 0x0Fu]);
    }
    putchar('\n');
    fflush(stdout);
}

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
        if (ready == EDEV_OK) capture(&hardware_bus);
        else printf("Pico I2C initialization failed (%d)\n", ready);
        fflush(stdout);
    }
}
