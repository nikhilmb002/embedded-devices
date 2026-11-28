#include "edev/backends/host_mock/i2c_mock.h"
#include <string.h>

static int mock_write(edev_i2c_bus_t *bus, uint8_t addr,
                      const uint8_t *buf, size_t len, bool nostop) {

    i2c_mock_t *m = bus->ctx;

    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_NACK; }

    if (m->n_writes < MOCK_LOG_MAX) {
    
        mock_write_t *w = &m->log[m->n_writes++];
        w->addr = addr; w->len = len; w->nostop = nostop;
        memcpy(w->data, buf, len < MOCK_BYTES_MAX ? len : MOCK_BYTES_MAX);
    }
    
    /* Register-style chips: first byte = register, rest = values. */
    m->reg_ptr = buf[0];
    
    for (size_t i = 1; i < len; i++) m->regs[(uint8_t)(buf[0] + i - 1)] = buf[i];
    
    return EDEV_OK;
}

static int mock_read(edev_i2c_bus_t *bus, uint8_t addr,
                     uint8_t *buf, size_t len, bool nostop) {

    (void)addr; (void)nostop;
    i2c_mock_t *m = bus->ctx;
    
    if (m->fail_next) { m->fail_next = false; return EDEV_ERR_NACK; }
    
    for (size_t i = 0; i < len; i++) buf[i] = m->regs[(uint8_t)(m->reg_ptr + i)];
    
    return EDEV_OK;
}

static const edev_i2c_ops_t mock_ops = { .write = mock_write, .read = mock_read };

void i2c_mock_init(edev_i2c_bus_t *bus, i2c_mock_t *ctx) {

    memset(ctx, 0, sizeof *ctx);
    bus->ops = &mock_ops;
    bus->ctx = ctx;
}