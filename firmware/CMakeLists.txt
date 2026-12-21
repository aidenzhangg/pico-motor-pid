# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.13)

# Target board: Raspberry Pi Pico 2 (RP2350, Arm Cortex-M33 cores).
# Must be set before the SDK is imported.
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Locates the Pico SDK via PICO_SDK_PATH (env var or -DPICO_SDK_PATH=...).
include(pico_sdk_import.cmake)

project(pico_motor_pid C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Write build/compile_commands.json so the editor can find the SDK headers.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (PICO_SDK_VERSION_STRING VERSION_LESS "2.0.0")
    message(FATAL_ERROR "Pico 2 (RP2350) needs Pico SDK 2.0.0 or newer (found ${PICO_SDK_VERSION_STRING})")
endif()

pico_sdk_init()

add_executable(motor_pid
    main.c
    motor.c
    encoder.c
    pid.c
    serial_cmd.c
)

target_compile_options(motor_pid PRIVATE -Wall)

target_link_libraries(motor_pid
    pico_stdlib
    hardware_pwm
    hardware_pio
    hardware_timer
)

# TODO: Phase 2 - when you write the PIO quadrature decoder, create
# quadrature_encoder.pio in this folder and uncomment the next line. It runs
# pioasm at build time and generates quadrature_encoder.pio.h for encoder.c.
# pico_generate_pio_header(motor_pid ${CMAKE_CURRENT_LIST_DIR}/quadrature_encoder.pio)

# printf()/getchar() go over USB CDC serial, not the UART pins.
pico_enable_stdio_usb(motor_pid 1)
pico_enable_stdio_uart(motor_pid 0)

# Produce motor_pid.uf2 (drag-and-drop file) plus .bin/.hex/.dis/.map.
pico_add_extra_outputs(motor_pid)
