cmake_minimum_required(VERSION 3.16)

# Support standalone build from bsp/hc32l19x directly
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
        set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/gcc-arm-none-eabi.cmake"
            CACHE FILEPATH "CMake toolchain file")
    endif()
    set(RT_TARGET_CPU "cortex-m0plus" CACHE STRING "" FORCE)
    set(RT_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "" FORCE)
    set(RT_BUILD_BSP  "none" CACHE STRING "" FORCE)
    project(rtthread_hc32l19x LANGUAGES C ASM)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_BINARY_DIR}/rtthread_nano")
    include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/binutils.cmake")
else()
    include("${CMAKE_SOURCE_DIR}/cmake/binutils.cmake")
endif()

set(HC32_FW_TARGET rtthread_hc32l19x)
set(HC32_LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/libraries/ldscripts/HC32L196PC_GCC_RTT.ld")

# Core HC32L19x HAL/DDL + CMSIS + Startup sources
set(HC32_HAL_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/cmsis/Device/HDSC/HC32L19X/Source/system_hc32l19x.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/cmsis/Device/HDSC/HC32L19X/Source/GCC/startup_hc32l19x.s
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/ddl.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/flash.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/gpio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/interrupts_hc32l19x.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/lpm.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/lptim.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/reset.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/sysctrl.c
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/src/uart.c
)

set(HC32_BSP_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/board.c
    ${CMAKE_CURRENT_SOURCE_DIR}/drv_lptimer_hc32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/drv_pm_hc32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/applications/main.c
)

add_executable(${HC32_FW_TARGET}
    ${HC32_HAL_SOURCES}
    ${HC32_BSP_SOURCES}
)

target_include_directories(${HC32_FW_TARGET} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/cmsis/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/cmsis/Device/HDSC/HC32L19X/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/libraries/hc32l19x_ddl/inc
)

target_compile_definitions(${HC32_FW_TARGET} PRIVATE
    HC32L19X
    HC32L19xPxxx
)

target_compile_options(${HC32_FW_TARGET} PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -mfloat-abi=soft
    -Os
    -Wall
)

target_link_libraries(${HC32_FW_TARGET} PRIVATE
    rtthread::nano
)

target_link_options(${HC32_FW_TARGET} PRIVATE
    -mcpu=cortex-m0plus
    -mthumb
    -mfloat-abi=soft
    -T${HC32_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${HC32_FW_TARGET}.map
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    --specs=nosys.specs
)

set_target_properties(${HC32_FW_TARGET} PROPERTIES
    LINK_DEPENDS "${HC32_LINKER_SCRIPT}"
)

rt_generate_extra_output(${HC32_FW_TARGET})
