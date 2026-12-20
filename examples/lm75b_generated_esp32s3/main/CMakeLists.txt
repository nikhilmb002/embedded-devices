idf_component_register(SRCS "main.c" PRIV_REQUIRES edev_espidf)

idf_build_get_property(python PYTHON)
set(drivergen "${CMAKE_CURRENT_LIST_DIR}/../../../tools/drivergen")
set(spec "${drivergen}/specs/lm75b.json")
set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(generated_driver "${generated_dir}/edev_generated_lm75b")

add_custom_command(
    OUTPUT "${generated_driver}.c" "${generated_driver}.h"
    COMMAND "${python}" -B "${drivergen}/generate.py" "${spec}" "${generated_dir}"
    DEPENDS "${spec}" "${drivergen}/generate.py" "${drivergen}/i2c_spec.py"
    VERBATIM
)
target_sources(${COMPONENT_LIB} PRIVATE "${generated_driver}.c")
target_include_directories(${COMPONENT_LIB} PRIVATE "${generated_dir}")
