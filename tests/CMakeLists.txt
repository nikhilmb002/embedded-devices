add_library(edev_mock STATIC ../src/backends/host_mock/i2c_mock.c)
target_include_directories(edev_mock PUBLIC ../include)
target_link_libraries(edev_mock PUBLIC edev_core)

enable_testing()

add_executable(test_ssd1306 test_ssd1306.c)
target_link_libraries(test_ssd1306 edev_mock edev_ssd1306)
add_test(NAME ssd1306 COMMAND test_ssd1306)

add_executable(test_mpu6050 test_mpu6050.c)
target_link_libraries(test_mpu6050 edev_mock edev_mpu6050 m)
add_test(NAME mpu6050 COMMAND test_mpu6050)

target_sources(edev_mock PRIVATE ../src/backends/host_mock/led_mock.c)

add_executable(test_ws2812 test_ws2812.c)
target_link_libraries(test_ws2812 edev_mock edev_ws2812)
add_test(NAME ws2812 COMMAND test_ws2812)