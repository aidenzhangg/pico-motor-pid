cmake_minimum_required(VERSION 3.13)
project(pico_motor_pid_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()

set(FW ${CMAKE_CURRENT_LIST_DIR}/../firmware)

function(add_firmware_test name)
    add_executable(${name} ${name}.c ${ARGN})
    target_include_directories(${name} PRIVATE stubs ${FW})
    # 1400 is a made-up value: the real one must be measured.
    target_compile_definitions(${name} PRIVATE ENCODER_COUNTS_PER_REV=1400)
    target_compile_options(${name} PRIVATE -Wall -Wextra)
    if (NOT WIN32)
        target_link_libraries(${name} m)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_firmware_test(test_logic ${FW}/pid.c ${FW}/serial_cmd.c)
add_firmware_test(test_control ${FW}/control.c ${FW}/motor.c ${FW}/encoder.c ${FW}/pid.c)
add_firmware_test(test_encoder)   # includes encoder.c itself, to reach its private count
add_firmware_test(test_sd ${FW}/sd_card.c ${FW}/sd_log.c)

# The whole program on a simulated board, for tools/run_hil_suite.py --sim.
add_executable(sim_board sim_board.c ${FW}/app.c ${FW}/control.c ${FW}/motor.c
               ${FW}/encoder.c ${FW}/pid.c ${FW}/serial_cmd.c)
target_include_directories(sim_board PRIVATE stubs ${FW})
target_compile_definitions(sim_board PRIVATE ENCODER_COUNTS_PER_REV=1400)
if (NOT WIN32)
    target_link_libraries(sim_board m)
endif()

find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
    add_test(NAME test_pio COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/test_pio.py)
    add_test(NAME test_sd_log COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/test_sd_log.py)
    # Needs tools/requirements.txt; exits with 77 (skipped) if that's missing.
    add_test(NAME test_hil_suite COMMAND ${Python3_EXECUTABLE}
             ${CMAKE_CURRENT_LIST_DIR}/test_hil_suite.py $<TARGET_FILE:sim_board>)
    set_tests_properties(test_hil_suite PROPERTIES SKIP_RETURN_CODE 77)
endif()
