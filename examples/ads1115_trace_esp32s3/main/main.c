#include <stdio.h>

#include "ads1115_capture.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "edev/backends/esp_idf/i2c_master.h"
#include "edev/drivers/adc/ads1115.h"
#include "edev/edev_delay.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void delay_ms(uint32_t milliseconds)
{
    vTaskDelay(pdMS_TO_TICKS(milliseconds));
}

void app_main(void)
{
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    usb_serial_jtag_vfs_use_driver();

    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_8,
        .scl_io_num = GPIO_NUM_9,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = ADS1115_ADDR_GND,
        .scl_speed_hz = 100000,
    };

    i2c_master_bus_handle_t controller;
    i2c_master_dev_handle_t device;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &controller));
    ESP_ERROR_CHECK(i2c_master_bus_add_device(controller, &device_config, &device));

    edev_espidf_i2c_t context;
    edev_i2c_bus_t bus;
    const int ready = edev_espidf_i2c_init(&bus, &context, device, ADS1115_ADDR_GND, 50);
    if (ready != EDEV_OK) {
        printf("ESP32-S3 I2C initialization failed (%d)\n", ready);
        return;
    }
    edev_set_delay_fn(delay_ms);

#ifdef EDEV_ADS1115_GENERATED
    puts("ADS1115 driver: generated");
#else
    puts("ADS1115 driver: handwritten");
#endif
    for (;;) {
        const int key = getchar();
        if (key == 'c') ads1115_trace_capture(&bus);
        else if (key == '?') puts("Press c to capture one ADS1115 sample.");
        else if (key == EOF) {
            clearerr(stdin);
            vTaskDelay(1);
        }
        fflush(stdout);
    }
}
