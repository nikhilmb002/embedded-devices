cmake_minimum_required(VERSION 3.13)

# Only declare the project when built standalone (e.g. host tests).
# When added as a subdirectory of a Pico project, the parent owns project().
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(embedded_devices VERSION 0.13.0 LANGUAGES C)
endif()

option(EDEV_BUILD_EXAMPLES "Build examples" OFF)
option(EDEV_BUILD_TESTS    "Build host unit tests" OFF)

# ---- Portable core: no hardware dependencies ----
add_library(edev_core STATIC
    src/bus/i2c_dev.c
    src/bus/spi_dev.c
    src/bus/onewire_dev.c
    src/bus/edev_delay.c
)
target_include_directories(edev_core PUBLIC include)

add_library(edev_i2c_trace STATIC src/trace/i2c_trace.c)
target_link_libraries(edev_i2c_trace PUBLIC edev_core)

# ---- Pico hardware backends: only when the Pico SDK is present ----
if(TARGET pico_stdlib)
    add_library(edev_backend_pico STATIC
        src/backends/pico/i2c_hw.c
    )
    target_include_directories(edev_backend_pico PUBLIC include)
    target_link_libraries(edev_backend_pico PUBLIC
        edev_core
        pico_stdlib
        hardware_i2c
    )

    # SPI hardware backend. Separate library so I2C-only users do not need SPI.
    add_library(edev_backend_pico_spi STATIC
        src/backends/pico/spi_hw.c
    )
    target_include_directories(edev_backend_pico_spi PUBLIC include)
    target_link_libraries(edev_backend_pico_spi PUBLIC
        edev_core
        pico_stdlib
        hardware_spi
    )

    # WS2812 LED backend (PIO). Separate library so I2C-only users do not need PIO.
    add_library(edev_backend_pico_led STATIC
        src/backends/pico/led_pio.c
    )
    pico_generate_pio_header(edev_backend_pico_led
        ${CMAKE_CURRENT_LIST_DIR}/src/backends/pico/ws2812.pio
    )
    target_include_directories(edev_backend_pico_led PUBLIC include)
    target_link_libraries(edev_backend_pico_led PUBLIC
        edev_core
        pico_stdlib
        hardware_pio
        hardware_clocks
    )

    # 1-Wire GPIO backend. Separate library so users without 1-Wire devices
    # do not pay for it.
    add_library(edev_backend_pico_onewire STATIC
        src/backends/pico/onewire_gpio.c
    )
    target_include_directories(edev_backend_pico_onewire PUBLIC include)
    target_link_libraries(edev_backend_pico_onewire PUBLIC
        edev_core
        pico_stdlib
        hardware_gpio
        hardware_timer
    )
endif()

# ---- Chip drivers: portable, depend only on edev_core ----
add_library(edev_ssd1306 STATIC
    src/drivers/display/ssd1306.c
)
target_include_directories(edev_ssd1306 PUBLIC include)
target_link_libraries(edev_ssd1306 PUBLIC edev_core)

add_library(edev_mpu6050 STATIC
    src/drivers/sensor/mpu6050.c
)
target_include_directories(edev_mpu6050 PUBLIC include)
target_link_libraries(edev_mpu6050 PUBLIC edev_core m)

# ---- Graphics layer: portable, works with any canvas ----
add_library(edev_gfx STATIC
    src/gfx/gfx.c
    src/gfx/font5x7.c
)
target_include_directories(edev_gfx PUBLIC include)
target_link_libraries(edev_gfx PUBLIC edev_core)

add_library(edev_fusion STATIC
    src/fusion/fusion.c
)
target_include_directories(edev_fusion PUBLIC include)
target_link_libraries(edev_fusion PUBLIC m)

add_library(edev_ws2812 STATIC src/drivers/led/ws2812.c)
target_include_directories(edev_ws2812 PUBLIC include)
target_link_libraries(edev_ws2812 PUBLIC edev_core)

add_library(edev_w25q32 STATIC src/drivers/storage/w25q32.c)
target_include_directories(edev_w25q32 PUBLIC include)
target_link_libraries(edev_w25q32 PUBLIC edev_core)

add_library(edev_ads1115 STATIC src/drivers/adc/ads1115.c)
target_include_directories(edev_ads1115 PUBLIC include)
target_link_libraries(edev_ads1115 PUBLIC edev_core)

add_library(edev_ds18b20 STATIC src/drivers/sensor/ds18b20.c)
target_include_directories(edev_ds18b20 PUBLIC include)
target_link_libraries(edev_ds18b20 PUBLIC edev_core)

add_library(edev_tmp117 STATIC src/drivers/sensor/tmp117.c)
target_include_directories(edev_tmp117 PUBLIC include)
target_link_libraries(edev_tmp117 PUBLIC edev_core)

if(EDEV_BUILD_EXAMPLES AND NOT TARGET ssd1306_demo)
    if(NOT TARGET pico_stdlib)
        message(FATAL_ERROR "Pico examples require an initialized Pico SDK. Build from examples/ssd1306_demo or enable EDEV_BUILD_EXAMPLES in a Pico SDK project.")
    endif()
    add_subdirectory(examples/ssd1306_demo)
endif()

if(EDEV_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
    add_subdirectory(examples/i2c_trace_demo)
endif()

