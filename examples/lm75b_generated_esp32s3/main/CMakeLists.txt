idf_component_register(SRCS "main.c" PRIV_REQUIRES edev_espidf)

idf_build_get_property(python PYTHON)
include("../../../tools/drivergen/GenerateDriver.cmake")
edev_add_generated_driver(${COMPONENT_LIB} lm75b "${python}")
