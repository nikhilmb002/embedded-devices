get_filename_component(edev_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
idf_component_register(
    SRCS "${edev_root}/src/backends/esp_idf/i2c_master.c"
         "${edev_root}/src/bus/i2c_dev.c"
         "${edev_root}/src/bus/edev_delay.c"
         "${edev_root}/src/drivers/adc/ads1115.c"
         "${edev_root}/src/trace/i2c_trace.c"
    INCLUDE_DIRS "${edev_root}/include"
    REQUIRES esp_driver_i2c
)
