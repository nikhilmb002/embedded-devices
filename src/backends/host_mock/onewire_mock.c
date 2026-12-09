#include "edev/backends/host_mock/onewire_mock.h"
#include <string.h>

static int mock_reset(edev_onewire_bus_t *bus, bool *present) {
    onewire_mock_t *m = bus->ctx;

    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }

    m->n_resets++;
    *present = m->present;
    return EDEV_OK;
}

static int mock_write_bit(edev_onewire_bus_t *bus, bool bit) {
    onewire_mock_t *m = bus->ctx;

    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }

    if (m->write_len < ONEWIRE_MOCK_MAX_BITS)
        m->write_log[m->write_len++] = bit;
    m->n_writes++;
    return EDEV_OK;
}

static int mock_read_bit(edev_onewire_bus_t *bus, bool *bit) {
    onewire_mock_t *m = bus->ctx;

    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }

    /* Idle line reads high when the test has not queued more bits. */
    *bit = (m->read_pos < m->read_len) ? m->read_bits[m->read_pos++] : true;
    m->n_reads++;
    return EDEV_OK;
}

static int mock_set_pullup(edev_onewire_bus_t *bus, bool on) {
    onewire_mock_t *m = bus->ctx;

    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_IO; }

    m->pullup = on;
    m->n_pullups++;
    return EDEV_OK;
}

static const edev_onewire_ops_t mock_ops = {
    .reset      = mock_reset,
    .write_bit  = mock_write_bit,
    .read_bit   = mock_read_bit,
    .set_pullup = mock_set_pullup,
};

void onewire_mock_init(edev_onewire_bus_t *bus, onewire_mock_t *ctx) {
    memset(ctx, 0, sizeof *ctx);
    bus->ops = &mock_ops;
    bus->ctx = ctx;
}
