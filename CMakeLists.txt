cmake_minimum_required(VERSION 3.10)
project(FXLocalGPIO)

include_directories(include)

# Shared Library
add_library(fxlocalgpio SHARED
    src/fx_local_gpio.c
    src/drivers/rk3506_20I12O_drv.c
    src/drivers/rk3506_20I12O_remap_drv.c
)

target_link_libraries(fxlocalgpio pthread)

# Test Application (C Demo)
add_executable(gpio_test_c examples/c/test_main.c)
target_link_libraries(gpio_test_c fxlocalgpio)
