add_executable(i2c_trace_demo main.c ads1115_sample.c)
target_link_libraries(i2c_trace_demo PRIVATE edev_i2c_trace edev_ads1115)

set(trace_file "${CMAKE_CURRENT_BINARY_DIR}/ads1115.ei2")
add_test(NAME i2c_trace_record COMMAND i2c_trace_demo record "${trace_file}")
set_tests_properties(i2c_trace_record PROPERTIES FIXTURES_SETUP ads1115_trace)
add_test(NAME i2c_trace_replay COMMAND i2c_trace_demo replay "${trace_file}")
set_tests_properties(i2c_trace_replay PROPERTIES FIXTURES_REQUIRED ads1115_trace)
