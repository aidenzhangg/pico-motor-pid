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

# Extras, all off by default. Turn one on with e.g. -DENABLE_OLED=ON.
option(ENCODER_USE_PIO "Count encoder edges with PIO instead of interrupts" OFF)
option(ENABLE_UART "Copy the log to UART0 (GP0/GP1)" OFF)
option(ENABLE_OLED "Show status on an SSD1306 OLED (I2C0, GP4/GP5)" OFF)
option(ENABLE_SD "Also log to a microSD card (SPI1, GP10-GP13)" OFF)

# Set this to a FreeRTOS-Kernel folder with the RP2350 port (for example the
# raspberrypi/FreeRTOS-Kernel repo) to also build motor_pid_freertos.
set(FREERTOS_KERNEL_PATH "" CACHE PATH "FreeRTOS-Kernel folder (optional)")
if (FREERTOS_KERNEL_PATH)
    include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2350_ARM_NTZ/FreeRTOS_Kernel_import.cmake)
endif()

# Same name as the program below: the VS Code Run button looks for <project name>.elf.
project(motor_pid C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Write build/compile_commands.json so the editor can find the SDK headers.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (PICO_SDK_VERSION_STRING VERSION_LESS "2.0.0")
    message(FATAL_ERROR "Pico 2 (RP2350) needs Pico SDK 2.0.0 or newer (found ${PICO_SDK_VERSION_STRING})")
endif()

pico_sdk_init()

# Everything except main() is shared by the bare-metal and FreeRTOS programs.
function(add_motor_program name main_file)
    add_executable(${name}
        ${main_file}
        app.c
        control.c
        motor.c
        encoder.c
        pid.c
        serial_cmd.c
    )

    target_compile_options(${name} PRIVATE -Wall -Wextra)

    target_compile_definitions(${name} PRIVATE
        ENCODER_USE_PIO=$<BOOL:${ENCODER_USE_PIO}>
        ENABLE_UART=$<BOOL:${ENABLE_UART}>
        ENABLE_OLED=$<BOOL:${ENABLE_OLED}>
        ENABLE_SD=$<BOOL:${ENABLE_SD}>
    )

    target_link_libraries(${name}
        pico_stdlib
        hardware_pwm
        hardware_sync
        hardware_timer
    )

    if (ENCODER_USE_PIO)
        # Runs pioasm, which generates quadrature_encoder.pio.h for encoder.c.
        pico_generate_pio_header(${name} ${CMAKE_CURRENT_LIST_DIR}/quadrature_encoder.pio)
        target_link_libraries(${name} hardware_pio)
    endif()
    if (ENABLE_UART)
        target_sources(${name} PRIVATE uart_telemetry.c)
        target_link_libraries(${name} hardware_uart)
    endif()
    if (ENABLE_OLED)
        target_sources(${name} PRIVATE oled.c)
        target_link_libraries(${name} hardware_i2c)
    endif()
    if (ENABLE_SD)
        target_sources(${name} PRIVATE sd_card.c sd_log.c)
        target_link_libraries(${name} hardware_spi)
    endif()

    # printf()/getchar() go over USB CDC serial, not the UART pins.
    pico_enable_stdio_usb(${name} 1)
    pico_enable_stdio_uart(${name} 0)

    # Produce a .uf2 (drag-and-drop file) plus .bin/.hex/.dis/.map.
    pico_add_extra_outputs(${name})
endfunction()

add_motor_program(motor_pid main.c)

if (FREERTOS_KERNEL_PATH)
    add_motor_program(motor_pid_freertos main_freertos.c)
    target_include_directories(motor_pid_freertos PRIVATE ${CMAKE_CURRENT_LIST_DIR})
    target_link_libraries(motor_pid_freertos FreeRTOS-Kernel-Heap4)
endif()
