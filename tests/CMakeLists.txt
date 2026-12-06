cmake_minimum_required(VERSION 3.16)

set(TEST_CONFIG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/config)

set(RTT_HOST_CORE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/clock.c
    ${CMAKE_SOURCE_DIR}/src/kservice.c
    ${CMAKE_SOURCE_DIR}/src/object.c
    ${CMAKE_SOURCE_DIR}/src/timer.c
    ${CMAKE_SOURCE_DIR}/components/hrpm/hrpm_lptimer.c
    ${CMAKE_SOURCE_DIR}/components/pm/pm.c
    ${CMAKE_SOURCE_DIR}/components/srtc/srtc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/test_stubs.c
)

set_source_files_properties(${CMAKE_SOURCE_DIR}/src/kservice.c
    PROPERTIES COMPILE_OPTIONS "-Wno-sign-compare")

function(add_hrpm_test TEST_NAME TEST_SRC)
    add_executable(${TEST_NAME} ${TEST_SRC} ${RTT_HOST_CORE_SOURCES})
    target_include_directories(${TEST_NAME} PRIVATE
        ${TEST_CONFIG_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/components/hrpm
        ${CMAKE_SOURCE_DIR}/components/pm
        ${CMAKE_SOURCE_DIR}/components/srtc
    )
    target_compile_options(${TEST_NAME} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endfunction()

add_hrpm_test(test_hrpm_lptimer test_hrpm_lptimer.c)
add_hrpm_test(test_timer_wrap   test_timer_wrap.c)
add_hrpm_test(test_pm           test_pm.c)
add_hrpm_test(test_srtc         test_srtc.c)
