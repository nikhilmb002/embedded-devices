#ifndef TEST_ESP_IDF_I2C_MASTER_H
#define TEST_ESP_IDF_I2C_MASTER_H

#include <stddef.h>
#include <stdint.h>

typedef struct test_i2c_device *i2c_master_dev_handle_t;
typedef int esp_err_t;

#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_ARG 0x102
#define ESP_ERR_TIMEOUT 0x107
#define ESP_ERR_INVALID_RESPONSE 0x108

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const uint8_t *write,
                              size_t length, int timeout_ms);
esp_err_t i2c_master_receive(i2c_master_dev_handle_t device, uint8_t *read,
                             size_t length, int timeout_ms);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const uint8_t *write,
                                      size_t write_length, uint8_t *read,
                                      size_t read_length, int timeout_ms);

#endif
