#include "edev/bus/i2c_dev.h"
#include "edev/trace/i2c_trace.h"
#include "test.h"

#include <string.h>

typedef struct {
    unsigned writes;
    unsigned reads;
    int result;
} upstream_t;

static int upstream_write(edev_i2c_bus_t *bus, uint8_t address, const uint8_t *data,
                          size_t length, bool nostop)
{
    upstream_t *upstream = bus->ctx;
    (void)address;
    (void)data;
    (void)length;
    (void)nostop;
    ++upstream->writes;
    return upstream->result;
}

static int upstream_read(edev_i2c_bus_t *bus, uint8_t address, uint8_t *data,
                         size_t length, bool nostop)
{
    upstream_t *upstream = bus->ctx;
    (void)address;
    CHECK(length == 2);
    CHECK(!nostop);
    ++upstream->reads;
    if (upstream->result == EDEV_OK && length == 2) {
        data[0] = 0x12;
        data[1] = 0x34;
    }
    return upstream->result;
}

static void test_round_trip(void)
{
    static const uint8_t expected[] = {
        'E','I','2','1', 3,0,0,0,
        2,0x48, 0,0,0,0, 1,0,0,0, 0,
        1,0x48, 0,0,0,0, 2,0,0,0, 0x12,0x34,
        1,0x48, 0xFE,0xFF,0xFF,0xFF, 2,0,0,0,
    };
    static const edev_i2c_ops_t ops = { .write = upstream_write, .read = upstream_read };
    upstream_t state = {0};
    edev_i2c_bus_t upstream = { .ops = &ops, .ctx = &state };
    edev_i2c_bus_t bus;
    edev_i2c_dev_t dev;
    edev_i2c_recorder_t recorder;
    edev_i2c_replay_t replay;
    edev_i2c_trace_t trace, copy;
    edev_i2c_trace_entry_t entries[3], copied_entries[3];
    uint8_t payload[3], copied_payload[3], data[2];
    uint8_t encoded[sizeof expected];

    CHECK(edev_i2c_trace_init(&trace, entries, 3, payload, sizeof payload) == EDEV_OK);
    CHECK(edev_i2c_record_init(&bus, &recorder, &upstream, &trace) == EDEV_OK);
    edev_i2c_dev_init(&dev, &bus, 0x48);
    CHECK(edev_i2c_dev_read_regs(&dev, 0x00, data, sizeof data) == EDEV_OK);
    CHECK(data[0] == 0x12 && data[1] == 0x34);
    state.result = EDEV_ERR_TIMEOUT;
    CHECK(edev_i2c_dev_read(&dev, data, sizeof data) == EDEV_ERR_TIMEOUT);
    CHECK(state.writes == 1 && state.reads == 2);
    CHECK(trace.count == 3 && trace.payload_size == 3 && !trace.overflow);

    size_t size = 0;
    CHECK(edev_i2c_trace_encode(&trace, NULL, 0, &size) == EDEV_OK);
    CHECK(size == sizeof expected);
    memset(encoded, 0xAB, sizeof encoded);
    CHECK(edev_i2c_trace_encode(&trace, encoded, sizeof encoded - 1, &size) == EDEV_ERR_NOSPACE);
    CHECK(size == sizeof expected && encoded[0] == 0xAB);
    CHECK(edev_i2c_trace_encode(&trace, encoded, sizeof encoded, &size) == EDEV_OK);
    CHECK(memcmp(encoded, expected, sizeof expected) == 0);

    CHECK(edev_i2c_trace_init(&copy, copied_entries, 3, copied_payload, sizeof copied_payload) == EDEV_OK);
    CHECK(edev_i2c_trace_decode(&copy, encoded, size) == EDEV_OK);
    CHECK(edev_i2c_trace_decode(&copy, encoded, size - 1) == EDEV_ERR_INVAL);
    encoded[4] = 2;  /* A complete extra entry is trailing data. */
    CHECK(edev_i2c_trace_decode(&copy, encoded, size) == EDEV_ERR_INVAL);
    encoded[4] = 3;
    encoded[8] = 4;  /* Reserved flag bit. */
    CHECK(edev_i2c_trace_decode(&copy, encoded, size) == EDEV_ERR_INVAL);
    CHECK(copy.count == 3 && copy.payload_size == 3 && !copy.overflow);
    CHECK(edev_i2c_replay_init(&bus, &replay, &copy) == EDEV_OK);
    CHECK(!edev_i2c_replay_finished(&replay));
    CHECK(edev_i2c_dev_read_regs(&dev, 0x00, data, sizeof data) == EDEV_OK);
    CHECK(data[0] == 0x12 && data[1] == 0x34);
    CHECK(edev_i2c_dev_read(&dev, data, sizeof data) == EDEV_ERR_TIMEOUT);
    CHECK(data[0] == 0x12 && data[1] == 0x34);
    CHECK(edev_i2c_replay_finished(&replay));
    CHECK(state.writes == 1 && state.reads == 2);

    CHECK(edev_i2c_dev_read(&dev, data, sizeof data) == EDEV_ERR_IO);
    CHECK(replay.mismatch && replay.next == 3 && !edev_i2c_replay_finished(&replay));
    CHECK(edev_i2c_replay_init(&bus, &replay, &copy) == EDEV_OK);
    CHECK(edev_i2c_dev_read_regs(&dev, 0x01, data, sizeof data) == EDEV_ERR_IO);
    CHECK(replay.mismatch && replay.next == 0);
    CHECK(edev_i2c_dev_read_regs(&dev, 0x00, data, sizeof data) == EDEV_ERR_IO);
    CHECK(edev_i2c_replay_init(&bus, &replay, &copy) == EDEV_OK);
    CHECK(edev_i2c_dev_write(&dev, data, 1) == EDEV_ERR_IO);  /* Missing repeated START. */
    CHECK(replay.mismatch && replay.next == 0);

    CHECK(edev_i2c_trace_init(&copy, copied_entries, 2, copied_payload, sizeof copied_payload) == EDEV_OK);
    CHECK(edev_i2c_trace_decode(&copy, expected, sizeof expected) == EDEV_ERR_NOSPACE);
    CHECK(copy.count == 0);
    CHECK(edev_i2c_trace_init(&copy, copied_entries, 3, NULL, 0) == EDEV_OK);
    CHECK(edev_i2c_trace_decode(&copy, expected, sizeof expected) == EDEV_ERR_NOSPACE);
    CHECK(copy.count == 0);
}

static void test_overflow(void)
{
    static const edev_i2c_ops_t ops = { .write = upstream_write, .read = upstream_read };
    upstream_t state = {0};
    edev_i2c_bus_t upstream = { .ops = &ops, .ctx = &state };
    edev_i2c_bus_t bus;
    edev_i2c_recorder_t recorder;
    edev_i2c_replay_t replay;
    edev_i2c_trace_t trace;
    edev_i2c_trace_entry_t entries[2];
    uint8_t buffer[2] = {0};
    uint8_t payload[1];

    CHECK(edev_i2c_trace_init(&trace, entries, 2, payload, sizeof payload) == EDEV_OK);
    CHECK(edev_i2c_record_init(&bus, &recorder, &upstream, &trace) == EDEV_OK);
    CHECK(edev_i2c_write(&bus, 0x48, buffer, 1, false) == EDEV_OK);
    CHECK(edev_i2c_read(&bus, 0x48, buffer, 2, false) == EDEV_OK);
    CHECK(buffer[0] == 0x12 && buffer[1] == 0x34);
    CHECK(trace.overflow && trace.count == 1 && trace.payload_size == 1);
    state.result = EDEV_ERR_NACK;
    CHECK(edev_i2c_write(&bus, 0x48, buffer, 1, false) == EDEV_ERR_NACK);
    CHECK(state.writes == 2 && state.reads == 1 && trace.count == 1);
    CHECK(edev_i2c_replay_init(&bus, &replay, &trace) == EDEV_ERR_INVAL);
    size_t size = 0;
    CHECK(edev_i2c_trace_encode(&trace, NULL, 0, &size) == EDEV_ERR_INVAL);

    CHECK(edev_i2c_trace_init(&trace, entries, 1, payload, sizeof payload) == EDEV_OK);
    CHECK(edev_i2c_write(&bus, 0x48, buffer, 1, false) == EDEV_ERR_NACK);
    CHECK(trace.count == 1 && trace.entries[0].result == EDEV_ERR_NACK);
    CHECK(edev_i2c_read(&bus, 0x48, buffer, 2, false) == EDEV_ERR_NACK);
    CHECK(trace.count == 1 && trace.overflow);
}

int main(void)
{
    test_round_trip();
    test_overflow();
    return TEST_SUMMARY();
}
