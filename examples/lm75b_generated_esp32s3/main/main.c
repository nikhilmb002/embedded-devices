#include <inttypes.h>
#include <stdio.h>

#include "edev/backends/esp_idf/i2c_master.h"
#include "edev_generated_lm75b.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_8,
        .scl_io_num = GPIO_NUM_9,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = EDEV_GENERATED_LM75B_ADDRESS,
        .scl_speed_hz = 100000,
    };
    i2c_master_bus_handle_t controller;
    i2c_master_dev_handle_t device;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &controller));
    ESP_ERROR_CHECK(i2c_master_bus_add_device(controller, &device_config, &device));

    edev_espidf_i2c_t context;
    edev_i2c_bus_t bus;
    const int ready = edev_espidf_i2c_init(&bus, &context, device,
                                          EDEV_GENERATED_LM75B_ADDRESS, 50);
    if (ready != EDEV_OK) {
        printf("LM75B I2C initialization failed (%d)\n", ready);
        return;
    }

    edev_i2c_dev_t sensor;
    edev_i2c_dev_init(&sensor, &bus, EDEV_GENERATED_LM75B_ADDRESS);
    bool discard_first = true;
    for (;;) {
        int64_t raw;
        const int result = edev_generated_lm75b_read(&sensor, 0, &raw);
        if (result != EDEV_OK) {
            printf("LM75B read failed (%d) at address 0x%02x\n",
                   result, (unsigned)EDEV_GENERATED_LM75B_ADDRESS);
        } else if (discard_first) {
            discard_first = false;
        } else {
            printf("LM75B: %.3f C (%" PRId64 " counts)\n",
                   edev_generated_lm75b_scale(raw), raw);
        }
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
