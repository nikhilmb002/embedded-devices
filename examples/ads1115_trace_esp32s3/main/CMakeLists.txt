idf_component_register(
    SRCS "main.c"
         "../../i2c_trace_demo/ads1115_sample.c"
         "../../i2c_trace_demo/ads1115_capture.c"
    INCLUDE_DIRS "../../i2c_trace_demo"
    PRIV_REQUIRES edev_espidf esp_driver_usb_serial_jtag
)

if(EDEV_ADS1115_GENERATED)
    idf_build_get_property(python PYTHON)
    include("../../../tools/drivergen/GenerateDriver.cmake")
    edev_add_generated_driver(${COMPONENT_LIB} ads1115 "${python}")
    target_sources(${COMPONENT_LIB} PRIVATE "../../i2c_trace_demo/ads1115_generated_sample.c")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE EDEV_ADS1115_GENERATED)
endif()
