#include "edev/backends/esp_idf/i2c_master.h"
#include "edev/bus/i2c_dev.h"
#include "test.h"

struct test_i2c_device {
    unsigned writes;
    unsigned reads;
    unsigned combined;
    uint8_t pointer;
    esp_err_t result;
};

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const uint8_t *write,
                              size_t length, int timeout_ms)
{
    ++device->writes;
    CHECK(length == 2);
    CHECK(write[0] == 0x11 && write[1] == 0x22);
    CHECK(timeout_ms == 50);
    return device->result;
}

esp_err_t i2c_master_receive(i2c_master_dev_handle_t device, uint8_t *read,
                             size_t length, int timeout_ms)
{
    ++device->reads;
    CHECK(length == 2);
    CHECK(timeout_ms == 50);
    if (device->result == ESP_OK && length == 2) {
        read[0] = 0xAB;
        read[1] = 0xCD;
    }
    return device->result;
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const uint8_t *write,
                                      size_t write_length, uint8_t *read,
                                      size_t read_length, int timeout_ms)
{
    ++device->combined;
    CHECK(write_length == 1 && read_length == 2);
    CHECK(timeout_ms == 50);
    device->pointer = write[0];
    if (device->result == ESP_OK && read_length == 2) {
        read[0] = 0xFF;
        read[1] = 0xFB;
    }
    return device->result;
}

int main(void)
{
    struct test_i2c_device sdk_device = {0};
    edev_espidf_i2c_t context;
    edev_i2c_bus_t bus;
    edev_i2c_dev_t device;
    uint8_t value[2] = {0};
    const uint8_t command[] = {0x11, 0x22};

    CHECK(edev_espidf_i2c_init(&bus, &context, &sdk_device, 0x80, 50) == EDEV_ERR_INVAL);
    CHECK(edev_espidf_i2c_init(&bus, &context, &sdk_device, 0x48, 0) == EDEV_ERR_INVAL);
    CHECK(edev_espidf_i2c_init(&bus, &context, &sdk_device, 0x48, 50) == EDEV_OK);
    edev_i2c_dev_init(&device, &bus, 0x48);

    CHECK(edev_i2c_dev_write(&device, command, sizeof command) == EDEV_OK);
    CHECK(edev_i2c_dev_read(&device, value, sizeof value) == EDEV_OK);
    CHECK(value[0] == 0xAB && value[1] == 0xCD);
    CHECK(sdk_device.writes == 1 && sdk_device.reads == 1 && sdk_device.combined == 0);

    CHECK(edev_i2c_dev_read_regs(&device, 0x00, value, sizeof value) == EDEV_OK);
    CHECK(sdk_device.writes == 1 && sdk_device.reads == 1 && sdk_device.combined == 1);
    CHECK(sdk_device.pointer == 0x00);
    CHECK(value[0] == 0xFF && value[1] == 0xFB);

    uint8_t pointer = 0x01;
    CHECK(edev_i2c_write(&bus, 0x48, &pointer, 1, true) == EDEV_OK);
    pointer = 0x03;
    sdk_device.result = ESP_ERR_INVALID_RESPONSE;
    CHECK(edev_i2c_dev_read(&device, value, sizeof value) == EDEV_ERR_NACK);
    CHECK(sdk_device.pointer == 0x01 && sdk_device.combined == 2);

    sdk_device.result = ESP_ERR_TIMEOUT;
    CHECK(edev_i2c_dev_read(&device, value, sizeof value) == EDEV_ERR_TIMEOUT);
    CHECK(sdk_device.reads == 2 && sdk_device.combined == 2);

    CHECK(edev_i2c_write(&bus, 0x48, command, sizeof command, true) == EDEV_ERR_NOSUPPORT);
    CHECK(edev_i2c_write(&bus, 0x48, &pointer, 1, true) == EDEV_OK);
    CHECK(edev_i2c_read(&bus, 0x49, value, sizeof value, false) == EDEV_ERR_INVAL);
    CHECK(edev_i2c_read(&bus, 0x48, value, sizeof value, true) == EDEV_ERR_NOSUPPORT);
    CHECK(edev_i2c_write(&bus, 0x48, &pointer, 1, true) == EDEV_OK);
    CHECK(edev_i2c_write(&bus, 0x48, command, sizeof command, false) == EDEV_ERR_NOSUPPORT);
    CHECK(sdk_device.writes == 1 && sdk_device.reads == 2 && sdk_device.combined == 2);

    sdk_device.result = ESP_FAIL;
    CHECK(edev_i2c_dev_write(&device, command, sizeof command) == EDEV_ERR_IO);
    return TEST_SUMMARY();
}
