cmake_minimum_required(VERSION 3.22.0)

file(TO_CMAKE_PATH "${SdkRootDirPath}" SDK_ROOT_CMAKE)
file(TO_CMAKE_PATH "${CMAKE_CURRENT_LIST_DIR}/board" APP_BOARD_PORT_PATH)
file(RELATIVE_PATH APP_BOARD_PORT_REL "${SDK_ROOT_CMAKE}" "${APP_BOARD_PORT_PATH}")

include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(nxp_base_01 LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${APP_BOARD_PORT_REL})

include(${SdkRootDirPath}/CMakeLists.txt)

mcux_add_source(
    SOURCES
        src/main.c
        src/demos/button_gpio/button_gpio_demo.c
        src/demos/gpio/gpio_demo.c
        src/demos/i2c/i2c_demo.c
        src/demos/i2c_p3t1755/i2c_p3t1755_demo.c
        src/demos/i3c_p3t1755/i3c_p3t1755_demo.c
        src/demos/flexspi_w25q64/flexspi_w25q64_demo.c
        src/demos/idle/idle_demo.c
        src/demos/pwm/pwm_demo.c
        src/demos/rgb_led/rgb_led_demo.c
        src/demos/rgb_pwm_led/rgb_pwm_led_demo.c
        src/demos/spi/spi_demo.c
        src/demos/timer/timer_demo.c
        src/demos/tsi_touch/tsi_touch_demo.c
        src/demos/uart_command/uart_command_demo.c
        src/demos/uart/uart_demo.c
)

mcux_add_include(
    INCLUDES
        src
        src/demos/button_gpio
        src/demos/gpio
        src/demos/i2c
        src/demos/i2c_p3t1755
        src/demos/i3c_p3t1755
        src/demos/flexspi_w25q64
        src/demos/idle
        src/demos/pwm
        src/demos/rgb_led
        src/demos/rgb_pwm_led
        src/demos/spi
        src/demos/timer
        src/demos/tsi_touch
        src/demos/uart_command
        src/demos/uart
        board/cm33_core0
)

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
