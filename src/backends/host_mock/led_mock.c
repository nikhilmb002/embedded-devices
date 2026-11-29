#include "edev/backends/host_mock/led_mock.h"
#include <string.h>

static int mock_write(edev_led_bus_t *bus, const uint8_t *buf, size_t len) {
    
    led_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; m->pending_len = 0; return EDEV_ERR_IO; }
    if (m->pending_len + len > LED_MOCK_BYTES_MAX) { m->pending_len = 0; return EDEV_ERR_IO; }

    memcpy(&m->pending[m->pending_len], buf, len);
    m->pending_len += len;
    m->n_writes++;
    return EDEV_OK;
}

static int mock_latch(edev_led_bus_t *bus) {

    led_mock_t *m = bus->ctx;
    if (m->fail_next) { m->fail_next = false; m->pending_len = 0; return EDEV_ERR_IO; }

    memcpy(m->frame, m->pending, m->pending_len);
    m->frame_len   = m->pending_len;
    m->pending_len = 0;
    m->n_latches++;
    return EDEV_OK;
}

static const edev_led_ops_t mock_ops = { .write = mock_write, .latch = mock_latch };

void led_mock_init(edev_led_bus_t *bus, led_mock_t *ctx) {

    memset(ctx, 0, sizeof *ctx);
    bus->ops = &mock_ops;
    bus->ctx = ctx;
}