#include "ads1115_sample.h"
#include "edev/bus/i2c_dev.h"
#include "edev/drivers/adc/ads1115.h"
#include "edev/trace/i2c_trace.h"

#include <stdio.h>
#include <string.h>

/* The simulated conversion is ready immediately and returns a fixed sample. */
typedef struct {
    uint8_t reg;
    uint16_t config;
} demo_adc_t;

static int adc_write(edev_i2c_bus_t *bus, uint8_t address, const uint8_t *data,
                     size_t length, bool nostop)
{
    if (address != 0x48) return EDEV_ERR_NACK;
    demo_adc_t *adc = bus->ctx;
    if (length == 1 && nostop && data[0] <= 1) {
        adc->reg = data[0];
        return EDEV_OK;
    }
    if (length == 3 && !nostop && data[0] == 1) {
        adc->config = ((uint16_t)data[1] << 8) | data[2];
        return EDEV_OK;
    }
    return EDEV_ERR_IO;
}

static int adc_read(edev_i2c_bus_t *bus, uint8_t address, uint8_t *data,
                    size_t length, bool nostop)
{
    if (address != 0x48) return EDEV_ERR_NACK;
    if (length != 2 || nostop) return EDEV_ERR_IO;
    const demo_adc_t *adc = bus->ctx;
    uint16_t word = adc->reg == 1 ? adc->config | 0x8000u : 26000;
    data[0] = (uint8_t)(word >> 8);
    data[1] = (uint8_t)word;
    return EDEV_OK;
}

static int save_trace(const edev_i2c_trace_t *trace, const char *path)
{
    uint8_t buffer[ADS1115_TRACE_FILE_CAPACITY];
    size_t size;
    int result = edev_i2c_trace_encode(trace, buffer, sizeof buffer, &size);
    if (result != EDEV_OK) return result;

    FILE *file = fopen(path, "wb");
    if (!file) return EDEV_ERR_IO;
    size_t written = fwrite(buffer, 1, size, file);
    int closed = fclose(file);
    return written == size && closed == 0 ? EDEV_OK : EDEV_ERR_IO;
}

static int load_trace(edev_i2c_trace_t *trace, const char *path)
{
    uint8_t buffer[ADS1115_TRACE_FILE_CAPACITY];
    FILE *file = fopen(path, "rb");
    if (!file) return EDEV_ERR_IO;

    size_t size = fread(buffer, 1, sizeof buffer, file);
    int extra = fgetc(file);
    bool failed = ferror(file) != 0;
    int closed = fclose(file);
    if (failed || closed != 0) return EDEV_ERR_IO;
    if (extra != EOF) return EDEV_ERR_NOSPACE;
    return edev_i2c_trace_decode(trace, buffer, size);
}

static int record(edev_i2c_trace_t *trace, const char *path, int16_t *counts)
{
    static const edev_i2c_ops_t ops = { .write = adc_write, .read = adc_read };
    demo_adc_t adc = {0};
    edev_i2c_bus_t upstream = { .ops = &ops, .ctx = &adc };
    edev_i2c_bus_t bus;
    edev_i2c_recorder_t recorder;

    int result = edev_i2c_record_init(&bus, &recorder, &upstream, trace);
    if (result == EDEV_OK) result = ads1115_trace_sample(&bus, counts);
    if (result == EDEV_OK) result = save_trace(trace, path);
    return result;
}

static int replay(edev_i2c_trace_t *trace, const char *path, int16_t *counts,
                  int *sample_result, bool generated)
{
    edev_i2c_bus_t bus;
    edev_i2c_replay_t replay;
    int result = load_trace(trace, path);
    if (result == EDEV_OK) result = edev_i2c_replay_init(&bus, &replay, trace);
    if (result != EDEV_OK) return result;

    if (generated && trace->count && trace->entries[0].nostop) {
        /* Handwritten captures start with a configuration read. Replay this
         * operation explicitly, then let the generated driver issue the conversion. */
        edev_i2c_dev_t device;
        uint8_t configuration[2];
        edev_i2c_dev_init(&device, &bus, ADS1115_ADDR_GND);
        result = edev_i2c_dev_read_regs(&device, 1, configuration, sizeof configuration);
        if (result != EDEV_OK) return result;
    }
    *sample_result = generated ? ads1115_generated_sample(&bus, counts)
                               : ads1115_trace_sample(&bus, counts);
    if (!edev_i2c_replay_finished(&replay)) {
        fprintf(stderr, "Replay stopped at transaction %zu of %zu%s\n",
                replay.next, trace->count, replay.mismatch ? " (mismatch)" : "");
        return EDEV_ERR_IO;
    }
    return EDEV_OK;
}

int main(int argc, char **argv)
{
    const bool recording = argc == 3 && strcmp(argv[1], "record") == 0;
    const bool replaying = (argc == 3 || argc == 4) && strcmp(argv[1], "replay") == 0;
    const bool generated = argc == 3 && strcmp(argv[1], "replay-generated") == 0;
    if (!recording && !replaying && !generated) {
        fprintf(stderr, "Usage: i2c_trace_demo record TRACE_FILE | replay TRACE_FILE [nack|timeout|io]"
                        " | replay-generated TRACE_FILE\n");
        return 1;
    }
    int expected = EDEV_OK;
    if (argc == 4) {
        if (strcmp(argv[3], "nack") == 0) expected = EDEV_ERR_NACK;
        else if (strcmp(argv[3], "timeout") == 0) expected = EDEV_ERR_TIMEOUT;
        else if (strcmp(argv[3], "io") == 0) expected = EDEV_ERR_IO;
        else {
            fprintf(stderr, "Expected error must be nack, timeout, or io\n");
            return 1;
        }
    }

    edev_i2c_trace_entry_t entries[ADS1115_TRACE_ENTRIES];
    uint8_t payload[ADS1115_TRACE_PAYLOAD];
    edev_i2c_trace_t trace;
    int16_t counts = 0;
    int sample_result = EDEV_OK;
    int result = edev_i2c_trace_init(&trace, entries, ADS1115_TRACE_ENTRIES,
                                     payload, sizeof payload);
    if (result == EDEV_OK) {
        result = recording
                 ? record(&trace, argv[2], &counts)
                 : replay(&trace, argv[2], &counts, &sample_result, generated);
    }

    if (result != EDEV_OK) {
        fprintf(stderr, "Trace %s failed (%d)\n", argv[1], result);
        return 1;
    }

    if (sample_result != expected) {
        fprintf(stderr, "ADS1115 returned %d, expected %d\n", sample_result, expected);
        return 1;
    }
    if (expected != EDEV_OK) {
        printf("replay: %zu transactions, ADS1115 returned expected %s (%d)\n",
               trace.count, argv[3], expected);
    } else {
        printf("%s: %zu transactions, ADS1115 AIN0 = %d counts\n",
               argv[1], trace.count, (int)counts);
    }
    return 0;
}
