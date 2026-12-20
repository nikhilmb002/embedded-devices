cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "Pico board")
if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Set PICO_SDK_PATH to the Pico SDK checkout.")
endif()
include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
project(ads1115_trace_example C CXX ASM)
pico_sdk_init()
if(NOT TARGET tinyusb_device)
    message(FATAL_ERROR "USB trace capture requires the Pico SDK TinyUSB submodule. Run git submodule update --init lib/tinyusb inside the SDK.")
endif()

add_subdirectory(../.. embedded-devices)

add_executable(ads1115_trace_pico
    main.c
    ../i2c_trace_demo/ads1115_sample.c
    ../i2c_trace_demo/ads1115_capture.c
)
target_include_directories(ads1115_trace_pico PRIVATE ../i2c_trace_demo)
target_link_libraries(ads1115_trace_pico PRIVATE edev_backend_pico edev_ads1115 edev_i2c_trace)
pico_enable_stdio_usb(ads1115_trace_pico 1)
pico_enable_stdio_uart(ads1115_trace_pico 0)
pico_add_extra_outputs(ads1115_trace_pico)
