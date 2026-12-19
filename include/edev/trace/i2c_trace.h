#ifndef EDEV_I2C_TRACE_H
#define EDEV_I2C_TRACE_H

#include "edev/bus/bus_i2c.h"

typedef struct {
    size_t length;
    size_t payload_offset;
    int result;
    uint8_t address;
    bool read;
    bool nostop;
} edev_i2c_trace_entry_t;

typedef struct {
    edev_i2c_trace_entry_t *entries;
    size_t capacity;
    size_t count;
    uint8_t *payload;
    size_t payload_capacity;
    size_t payload_size;
    bool overflow;
} edev_i2c_trace_t;

typedef struct {
    edev_i2c_bus_t *upstream;
    edev_i2c_trace_t *trace;
} edev_i2c_recorder_t;

typedef struct {
    const edev_i2c_trace_t *trace;
    size_t next;
    bool mismatch;
} edev_i2c_replay_t;

/* Initialize or reset caller-owned storage. payload can be NULL for zero capacity. */
int edev_i2c_trace_init(edev_i2c_trace_t *trace,
                        edev_i2c_trace_entry_t *entries, size_t capacity,
                        uint8_t *payload, size_t payload_capacity);

/* Wrap an existing bus. A full trace stops capturing and latches overflow.
 * The upstream transaction and its result are preserved. */
int edev_i2c_record_init(edev_i2c_bus_t *bus, edev_i2c_recorder_t *recorder,
                         edev_i2c_bus_t *upstream, edev_i2c_trace_t *trace);

/* Replay a complete trace. Keep the trace and its storage unchanged during replay.
 * A mismatch latches, returns EDEV_ERR_IO and leaves the entry unconsumed. */
int edev_i2c_replay_init(edev_i2c_bus_t *bus, edev_i2c_replay_t *replay,
                         const edev_i2c_trace_t *trace);
bool edev_i2c_replay_finished(const edev_i2c_replay_t *replay);

/* Pass NULL and zero capacity to query the encoded size. On insufficient
 * capacity, EDEV_ERR_NOSPACE returns the required size through size. */
int edev_i2c_trace_encode(const edev_i2c_trace_t *trace, uint8_t *buffer,
                          size_t capacity, size_t *size);

/* Decode into initialized storage. The trace is preserved on failure.
 * Encoding and decoding require separate buffers from the trace storage. */
int edev_i2c_trace_decode(edev_i2c_trace_t *trace, const uint8_t *buffer,
                          size_t size);

#endif
