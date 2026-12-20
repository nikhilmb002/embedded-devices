idf_component_register(
    SRCS "main.c"
         "../../i2c_trace_demo/ads1115_sample.c"
         "../../i2c_trace_demo/ads1115_capture.c"
    INCLUDE_DIRS "../../i2c_trace_demo"
    PRIV_REQUIRES edev_espidf esp_driver_usb_serial_jtag
)
