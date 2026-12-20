#include <stdio.h>

#include "ads1115_capture.h"
#include "ads1115_sample.h"
#include "edev/trace/i2c_trace.h"

void ads1115_trace_capture(edev_i2c_bus_t *hardware_bus)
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
#ifdef EDEV_ADS1115_GENERATED
    result = ads1115_generated_sample(&bus, &counts);
#else
    result = ads1115_trace_sample(&bus, &counts);
#endif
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
