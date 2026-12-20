find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
include("../../tools/drivergen/GenerateDriver.cmake")
add_executable(i2c_trace_demo main.c ads1115_sample.c ads1115_generated_sample.c)
edev_add_generated_driver(i2c_trace_demo ads1115 "${Python3_EXECUTABLE}")
target_link_libraries(i2c_trace_demo PRIVATE edev_i2c_trace edev_ads1115)

set(trace_file "${CMAKE_CURRENT_BINARY_DIR}/ads1115.ei2")
add_test(NAME i2c_trace_record COMMAND i2c_trace_demo record "${trace_file}")
set_tests_properties(i2c_trace_record PROPERTIES FIXTURES_SETUP ads1115_trace)
add_test(NAME i2c_trace_replay COMMAND i2c_trace_demo replay "${trace_file}")
set_tests_properties(i2c_trace_replay PROPERTIES FIXTURES_REQUIRED ads1115_trace)

function(add_ads1115_hardware_replay board transactions counts)
    foreach(mode IN ITEMS replay replay-generated)
        string(REPLACE "-" "_" test_mode "${mode}")
        add_test(NAME i2c_trace_${test_mode}_${board}
        COMMAND ${CMAKE_COMMAND}
            "-DDEMO=$<TARGET_FILE:i2c_trace_demo>"
            "-DMODE=${mode}"
            "-DTRACE_FILE=${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/ads1115/${board}-grounded.ei2"
            "-DEXPECTED_TRANSACTIONS=${transactions}"
            "-DEXPECTED_COUNTS=${counts}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_replay.cmake"
        )
    endforeach()
endfunction()

add_ads1115_hardware_replay(pico2 19 -5)
add_ads1115_hardware_replay(esp32s3 27 -7)
