#include "edev/trace/i2c_trace.h"

#include <limits.h>
#include <string.h>

enum { FILE_HEADER_SIZE = 8, ENTRY_HEADER_SIZE = 10 };
static const uint8_t format_id[] = { 'E', 'I', '2', '1' };

static bool has_storage(const edev_i2c_trace_t *trace)
{
    return trace && trace->entries && trace->capacity != 0
           && trace->count <= trace->capacity && trace->payload_size <= trace->payload_capacity
           && (trace->payload || trace->payload_capacity == 0);
}

static size_t payload_length(const edev_i2c_trace_entry_t *entry)
{
    return entry->read && entry->result != EDEV_OK ? 0 : entry->length;
}

int edev_i2c_trace_init(edev_i2c_trace_t *trace,
                        edev_i2c_trace_entry_t *entries, size_t capacity,
                        uint8_t *payload, size_t payload_capacity)
{
    if (!trace || !entries || capacity == 0 || (!payload && payload_capacity != 0))
        return EDEV_ERR_INVAL;

    *trace = (edev_i2c_trace_t){
        .entries = entries, .capacity = capacity,
        .payload = payload, .payload_capacity = payload_capacity,
    };
    return EDEV_OK;
}

static void record_entry(edev_i2c_trace_t *trace, edev_i2c_trace_entry_t entry,
                         const uint8_t *data)
{
    if (trace->overflow) return;

    const size_t used = payload_length(&entry);
    if (trace->count == trace->capacity || used > trace->payload_capacity - trace->payload_size) {
        trace->overflow = true;
        return;
    }

    entry.payload_offset = trace->payload_size;
    if (used != 0) memcpy(trace->payload + trace->payload_size, data, used);
    trace->payload_size += used;
    trace->entries[trace->count++] = entry;
}

static int record_write(edev_i2c_bus_t *bus, uint8_t address, const uint8_t *data,
                        size_t length, bool nostop)
{
    edev_i2c_recorder_t *recorder = bus->ctx;
    int result = edev_i2c_write(recorder->upstream, address, data, length, nostop);
    record_entry(recorder->trace, (edev_i2c_trace_entry_t){
        .length = length, .result = result, .address = address, .nostop = nostop,
    }, data);
    return result;
}

static int record_read(edev_i2c_bus_t *bus, uint8_t address, uint8_t *data,
                       size_t length, bool nostop)
{
    edev_i2c_recorder_t *recorder = bus->ctx;
    int result = edev_i2c_read(recorder->upstream, address, data, length, nostop);
    record_entry(recorder->trace, (edev_i2c_trace_entry_t){
        .length = length, .result = result, .address = address, .read = true, .nostop = nostop,
    }, data);
    return result;
}

int edev_i2c_record_init(edev_i2c_bus_t *bus, edev_i2c_recorder_t *recorder,
                         edev_i2c_bus_t *upstream, edev_i2c_trace_t *trace)
{
    static const edev_i2c_ops_t ops = { .write = record_write, .read = record_read };

    if (!bus || !recorder || !upstream || !upstream->ops || bus == upstream || !has_storage(trace))
        return EDEV_ERR_INVAL;

    *recorder = (edev_i2c_recorder_t){ .upstream = upstream, .trace = trace };
    *bus = (edev_i2c_bus_t){ .ops = &ops, .ctx = recorder };
    return EDEV_OK;
}

static bool valid_trace(const edev_i2c_trace_t *trace)
{
    if (!has_storage(trace) || trace->overflow) return false;

    size_t offset = 0;
    for (size_t i = 0; i < trace->count; ++i) {
        const edev_i2c_trace_entry_t *entry = &trace->entries[i];
        size_t length = payload_length(entry);
        if (entry->length == 0 || entry->payload_offset != offset ||
            length > trace->payload_size - offset)
            return false;
        offset += length;
    }
    return offset == trace->payload_size;
}

static const edev_i2c_trace_entry_t *current_entry(edev_i2c_replay_t *replay,
                                                  uint8_t address, size_t length,
                                                  bool read, bool nostop)
{
    if (!replay->mismatch && replay->next < replay->trace->count) {
        const edev_i2c_trace_entry_t *entry = &replay->trace->entries[replay->next];
        if (entry->address == address && entry->length == length &&
            entry->read == read && entry->nostop == nostop)
            return entry;
    }
    replay->mismatch = true;
    return NULL;
}

static int replay_write(edev_i2c_bus_t *bus, uint8_t address, const uint8_t *data,
                        size_t length, bool nostop)
{
    edev_i2c_replay_t *replay = bus->ctx;
    const edev_i2c_trace_entry_t *entry = current_entry(replay, address, length, false, nostop);
    if (!entry) return EDEV_ERR_IO;

    if (memcmp(data, replay->trace->payload + entry->payload_offset, length) != 0) {
        replay->mismatch = true;
        return EDEV_ERR_IO;
    }
    ++replay->next;
    return entry->result;
}

static int replay_read(edev_i2c_bus_t *bus, uint8_t address, uint8_t *data,
                       size_t length, bool nostop)
{
    edev_i2c_replay_t *replay = bus->ctx;
    const edev_i2c_trace_entry_t *entry = current_entry(replay, address, length, true, nostop);
    if (!entry) return EDEV_ERR_IO;

    if (entry->result == EDEV_OK)
        memcpy(data, replay->trace->payload + entry->payload_offset, length);
    ++replay->next;
    return entry->result;
}

int edev_i2c_replay_init(edev_i2c_bus_t *bus, edev_i2c_replay_t *replay,
                         const edev_i2c_trace_t *trace)
{
    static const edev_i2c_ops_t ops = { .write = replay_write, .read = replay_read };

    if (!bus || !replay || !valid_trace(trace)) return EDEV_ERR_INVAL;
    *replay = (edev_i2c_replay_t){ .trace = trace };
    *bus = (edev_i2c_bus_t){ .ops = &ops, .ctx = replay };
    return EDEV_OK;
}

bool edev_i2c_replay_finished(const edev_i2c_replay_t *replay)
{
    return replay && replay->trace && !replay->mismatch && replay->next == replay->trace->count;
}

static void put_u32(uint8_t *buffer, uint32_t value)
{
    for (size_t i = 0; i < 4; ++i) buffer[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t get_u32(const uint8_t *buffer)
{
    return (uint32_t)buffer[0] | ((uint32_t)buffer[1] << 8)
           | ((uint32_t)buffer[2] << 16) | ((uint32_t)buffer[3] << 24);
}

int edev_i2c_trace_encode(const edev_i2c_trace_t *trace, uint8_t *buffer,
                          size_t capacity, size_t *size)
{
    if (!size || (!buffer && capacity != 0) || !valid_trace(trace))
        return EDEV_ERR_INVAL;
#if SIZE_MAX > UINT32_MAX
    if (trace->count > UINT32_MAX) return EDEV_ERR_INVAL;
#endif
    if (trace->payload_size > SIZE_MAX - FILE_HEADER_SIZE ||
        trace->count > (SIZE_MAX - FILE_HEADER_SIZE - trace->payload_size) / ENTRY_HEADER_SIZE)
        return EDEV_ERR_NOSPACE;

#if SIZE_MAX > UINT32_MAX || INT_MAX > INT32_MAX
    for (size_t i = 0; i < trace->count; ++i) {
        const edev_i2c_trace_entry_t *entry = &trace->entries[i];
#if SIZE_MAX > UINT32_MAX
        if (entry->length > UINT32_MAX) return EDEV_ERR_INVAL;
#endif
#if INT_MAX > INT32_MAX
        if (entry->result < INT32_MIN || entry->result > INT32_MAX) return EDEV_ERR_INVAL;
#endif
    }
#endif

    *size = FILE_HEADER_SIZE + ENTRY_HEADER_SIZE * trace->count + trace->payload_size;
    if (!buffer) return EDEV_OK;
    if (capacity < *size) return EDEV_ERR_NOSPACE;

    memcpy(buffer, format_id, sizeof format_id);
    put_u32(buffer + 4, (uint32_t)trace->count);
    uint8_t *cursor = buffer + FILE_HEADER_SIZE;
    for (size_t i = 0; i < trace->count; ++i) {
        const edev_i2c_trace_entry_t *entry = &trace->entries[i];
        const size_t length = payload_length(entry);
        cursor[0] = (uint8_t)((entry->read ? 1u : 0u) | (entry->nostop ? 2u : 0u));
        cursor[1] = entry->address;
        put_u32(cursor + 2, (uint32_t)entry->result);
        put_u32(cursor + 6, (uint32_t)entry->length);
        cursor += ENTRY_HEADER_SIZE;
        if (length != 0) memcpy(cursor, trace->payload + entry->payload_offset, length);
        cursor += length;
    }
    return EDEV_OK;
}

/* The first pass checks framing and capacity. The second fills the trace. */
static int decode_entries(edev_i2c_trace_t *trace, const uint8_t *cursor,
                          size_t remaining, uint32_t count, bool write)
{
    size_t offset = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (remaining < ENTRY_HEADER_SIZE || cursor[0] > 3) return EDEV_ERR_INVAL;

        uint32_t wire_result = get_u32(cursor + 2);
        int64_t result = wire_result;
        if (wire_result > INT32_MAX) result -= INT64_C(4294967296);
        uint32_t length = get_u32(cursor + 6);
        if (length == 0 || result < INT_MIN || result > INT_MAX) return EDEV_ERR_INVAL;
#if SIZE_MAX < UINT32_MAX
        if (length > SIZE_MAX) return EDEV_ERR_INVAL;
#endif
        edev_i2c_trace_entry_t entry = {
            .length = length, .payload_offset = offset, .result = (int)result,
            .address = cursor[1], .read = (cursor[0] & 1u) != 0, .nostop = (cursor[0] & 2u) != 0,
        };
        cursor += ENTRY_HEADER_SIZE;
        remaining -= ENTRY_HEADER_SIZE;
        const size_t used = payload_length(&entry);
        if (used > remaining) return EDEV_ERR_INVAL;
        if (used > trace->payload_capacity - offset) return EDEV_ERR_NOSPACE;

        if (write) {
            trace->entries[i] = entry;
            if (used != 0) memcpy(trace->payload + offset, cursor, used);
        }

        cursor += used;
        remaining -= used;
        offset += used;
    }
    if (remaining != 0) return EDEV_ERR_INVAL;

    if (write) {
        trace->count = count;
        trace->payload_size = offset;
        trace->overflow = false;
    }
    return EDEV_OK;
}

int edev_i2c_trace_decode(edev_i2c_trace_t *trace, const uint8_t *buffer, size_t size)
{
    if (!has_storage(trace) || !buffer || size < FILE_HEADER_SIZE ||
        memcmp(buffer, format_id, sizeof format_id) != 0)
        return EDEV_ERR_INVAL;

    uint32_t count = get_u32(buffer + 4);
    const size_t remaining = size - FILE_HEADER_SIZE;
    if (count > remaining / ENTRY_HEADER_SIZE) return EDEV_ERR_INVAL;
    if (count > trace->capacity) return EDEV_ERR_NOSPACE;

    const uint8_t *cursor = buffer + FILE_HEADER_SIZE;
    int result = decode_entries(trace, cursor, remaining, count, false);
    if (result != EDEV_OK) return result;
    return decode_entries(trace, cursor, remaining, count, true);
}
