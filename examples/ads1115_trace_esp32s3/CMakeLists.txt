cmake_minimum_required(VERSION 3.22)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../ports/edev_espidf")
include("$ENV{IDF_PATH}/tools/cmake/project.cmake")
project(ads1115_trace_esp32s3)
