#include "edev/backends/esp_idf/i2c_master.h"

static int map_result(esp_err_t result)
{
    switch (result) {
        case ESP_OK: return EDEV_OK;
        case ESP_ERR_INVALID_RESPONSE: return EDEV_ERR_NACK;
        case ESP_ERR_TIMEOUT: return EDEV_ERR_TIMEOUT;
        case ESP_ERR_INVALID_ARG: return EDEV_ERR_INVAL;
        default: return EDEV_ERR_IO;
    }
}

static int write_bus(edev_i2c_bus_t *bus, uint8_t address, const uint8_t *data,
                     size_t length, bool nostop)
{
    edev_espidf_i2c_t *context = bus->ctx;
    const bool already_pending = context->pointer_pending;
    context->pointer_pending = false;
    if (address != context->address) return EDEV_ERR_INVAL;
    if (already_pending) return EDEV_ERR_NOSUPPORT;

    if (!nostop) {
        return map_result(i2c_master_transmit(context->device, data, length, context->timeout_ms));
    }
    if (length != 1) return EDEV_ERR_NOSUPPORT;
    context->pointer = data[0];
    context->pointer_pending = true;
    return EDEV_OK;
}

static int read_bus(edev_i2c_bus_t *bus, uint8_t address, uint8_t *data,
                    size_t length, bool nostop)
{
    edev_espidf_i2c_t *context = bus->ctx;
    const bool combined = context->pointer_pending;
    context->pointer_pending = false;
    if (address != context->address) return EDEV_ERR_INVAL;
    if (nostop) return EDEV_ERR_NOSUPPORT;

    if (combined) {
        return map_result(i2c_master_transmit_receive(context->device, &context->pointer, 1,
                                                     data, length, context->timeout_ms));
    }
    return map_result(i2c_master_receive(context->device, data, length, context->timeout_ms));
}

int edev_espidf_i2c_init(edev_i2c_bus_t *bus, edev_espidf_i2c_t *context,
                        i2c_master_dev_handle_t device, uint8_t address, int timeout_ms)
{
    static const edev_i2c_ops_t ops = { .write = write_bus, .read = read_bus };
    if (!bus || !context || !device || address > 0x7F || timeout_ms <= 0)
        return EDEV_ERR_INVAL;

    *context = (edev_espidf_i2c_t){
        .device = device, .address = address, .timeout_ms = timeout_ms,
    };
    *bus = (edev_i2c_bus_t){ .ops = &ops, .ctx = context };
    return EDEV_OK;
}
