set(edev_drivergen_dir "${CMAKE_CURRENT_LIST_DIR}")

function(edev_add_generated_driver target device python)
    set(spec "${edev_drivergen_dir}/specs/${device}.json")
    set(output_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
    set(driver "${output_dir}/edev_generated_${device}")
    add_custom_command(
        OUTPUT "${driver}.c" "${driver}.h"
        COMMAND "${python}" -B "${edev_drivergen_dir}/generate.py" "${spec}" "${output_dir}"
        DEPENDS "${spec}" "${edev_drivergen_dir}/generate.py"
                "${edev_drivergen_dir}/i2c_spec.py" "${edev_drivergen_dir}/spi_spec.py"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${driver}.c")
    target_include_directories(${target} PRIVATE "${output_dir}")
endfunction()
