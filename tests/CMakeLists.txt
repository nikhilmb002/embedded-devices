add_library(edev_mock STATIC
    ../src/backends/host_mock/i2c_mock.c
    ../src/backends/host_mock/spi_mock.c
    ../src/backends/host_mock/led_mock.c
    ../src/backends/host_mock/flash_sim.c
    ../src/backends/host_mock/onewire_mock.c
    ../src/backends/host_mock/ds18b20_sim.c
)
target_include_directories(edev_mock PUBLIC ../include)
target_link_libraries(edev_mock PUBLIC edev_core)

enable_testing()

add_executable(test_ssd1306 test_ssd1306.c)
target_link_libraries(test_ssd1306 edev_mock edev_ssd1306)
add_test(NAME ssd1306 COMMAND test_ssd1306)

add_executable(test_mpu6050 test_mpu6050.c)
target_link_libraries(test_mpu6050 edev_mock edev_mpu6050 m)
add_test(NAME mpu6050 COMMAND test_mpu6050)

add_executable(test_ws2812 test_ws2812.c)
target_link_libraries(test_ws2812 edev_mock edev_ws2812)
add_test(NAME ws2812 COMMAND test_ws2812)

add_executable(test_spi_dev test_spi_dev.c)
target_link_libraries(test_spi_dev edev_mock)
add_test(NAME spi_dev COMMAND test_spi_dev)

add_executable(test_w25q32 test_w25q32.c)
target_link_libraries(test_w25q32 edev_mock edev_w25q32)
add_test(NAME w25q32 COMMAND test_w25q32)

add_executable(test_ads1115 test_ads1115.c)
target_link_libraries(test_ads1115 edev_mock edev_ads1115)
add_test(NAME ads1115 COMMAND test_ads1115)

add_executable(test_onewire test_onewire.c)
target_link_libraries(test_onewire edev_mock)
add_test(NAME onewire COMMAND test_onewire)

add_executable(test_ds18b20 test_ds18b20.c)
target_link_libraries(test_ds18b20 edev_mock edev_ds18b20)
add_test(NAME ds18b20 COMMAND test_ds18b20)

add_executable(test_tmp117 test_tmp117.c)
target_link_libraries(test_tmp117 edev_mock edev_tmp117)
add_test(NAME tmp117 COMMAND test_tmp117)

add_executable(test_i2c_trace test_i2c_trace.c)
target_link_libraries(test_i2c_trace edev_i2c_trace)
add_test(NAME i2c_trace COMMAND test_i2c_trace)

add_executable(test_espidf_i2c test_espidf_i2c.c ../src/backends/esp_idf/i2c_master.c)
target_include_directories(test_espidf_i2c PRIVATE espidf_stub)
target_link_libraries(test_espidf_i2c edev_core)
add_test(NAME espidf_i2c COMMAND test_espidf_i2c)
