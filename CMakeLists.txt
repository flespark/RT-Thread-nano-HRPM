cmake_minimum_required(VERSION 3.16)

project(RT-Thread-nano-HRPM LANGUAGES C ASM)

# ---------- Configuration Options ----------
set(RT_TARGET_CPU "cortex-m0plus" CACHE STRING
    "Target ARM CPU port (cortex-m0, cortex-m0plus, cortex-m3, cortex-m4, cortex-m7, none)")
set_property(CACHE RT_TARGET_CPU PROPERTY STRINGS
    "cortex-m0" "cortex-m0plus" "cortex-m3" "cortex-m4" "cortex-m7" "none")

set(RT_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bsp/template" CACHE PATH
    "Directory containing user rtconfig.h")

option(RT_USING_HRPM    "Compile HRPM dual-LPTimer relay component" ON)
option(RT_USING_PM      "Compile lightweight Nano PM 2.0 component" ON)
option(RT_USING_SRTC    "Compile software RTC component" ON)
option(RT_USING_FINSH   "Compile FinSH/msh shell component" OFF)
option(RT_BUILD_TESTS   "Build native host unit tests" OFF)

# ---------- Core Kernel Sources ----------
set(RTT_KERNEL_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/clock.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/components.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cpu.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/device.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/idle.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ipc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/irq.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/kservice.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mem.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/memheap.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mempool.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/object.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scheduler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/slab.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/thread.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/timer.c
)

set(RTT_INCLUDE_DIRS
    ${RT_CONFIG_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# ---------- Optional Components ----------
set(RTT_COMPONENT_SOURCES "")

if(RT_USING_HRPM)
    list(APPEND RTT_COMPONENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/components/hrpm/hrpm_lptimer.c
    )
    list(APPEND RTT_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/components/hrpm
    )
endif()

if(RT_USING_PM)
    list(APPEND RTT_COMPONENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/components/pm/pm.c
    )
    list(APPEND RTT_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/components/pm
    )
endif()

if(RT_USING_SRTC)
    list(APPEND RTT_COMPONENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/components/srtc/srtc.c
    )
    list(APPEND RTT_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/components/srtc
    )
endif()

if(RT_USING_FINSH)
    list(APPEND RTT_COMPONENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh/cmd.c
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh/msh.c
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh/msh_file.c
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh/msh_parse.c
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh/shell.c
    )
    list(APPEND RTT_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/components/finsh
    )
endif()

# ---------- Architecture Port (libcpu) ----------
set(RTT_LIBCPU_SOURCES "")

if(NOT RT_TARGET_CPU STREQUAL "none")
    set(RTT_CPU_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libcpu/arm/${RT_TARGET_CPU}")
    if(NOT EXISTS "${RTT_CPU_DIR}/cpuport.c")
        message(FATAL_ERROR "Unsupported RT_TARGET_CPU='${RT_TARGET_CPU}': ${RTT_CPU_DIR}/cpuport.c not found")
    endif()

    list(APPEND RTT_LIBCPU_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/libcpu/arm/common/backtrace.c
        ${CMAKE_CURRENT_SOURCE_DIR}/libcpu/arm/common/div0.c
        ${CMAKE_CURRENT_SOURCE_DIR}/libcpu/arm/common/showmem.c
        ${RTT_CPU_DIR}/cpuport.c
    )

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        list(APPEND RTT_LIBCPU_SOURCES ${RTT_CPU_DIR}/context_gcc.S)
    elseif(CMAKE_C_COMPILER_ID MATCHES "IAR")
        list(APPEND RTT_LIBCPU_SOURCES ${RTT_CPU_DIR}/context_iar.S)
    elseif(CMAKE_C_COMPILER_ID MATCHES "ARMCC|ARMClang")
        list(APPEND RTT_LIBCPU_SOURCES ${RTT_CPU_DIR}/context_rvds.S)
    else()
        list(APPEND RTT_LIBCPU_SOURCES ${RTT_CPU_DIR}/context_gcc.S)
    endif()

    if(EXISTS "${RTT_CPU_DIR}/cpu_cache.c")
        list(APPEND RTT_LIBCPU_SOURCES ${RTT_CPU_DIR}/cpu_cache.c)
    endif()
endif()

# ---------- Library Target ----------
if(NOT RT_TARGET_CPU STREQUAL "none")
    add_library(rtthread_nano STATIC
        ${RTT_KERNEL_SOURCES}
        ${RTT_COMPONENT_SOURCES}
        ${RTT_LIBCPU_SOURCES}
    )
    add_library(rtthread::nano ALIAS rtthread_nano)

    target_include_directories(rtthread_nano PUBLIC ${RTT_INCLUDE_DIRS})

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_definitions(rtthread_nano PUBLIC RT_DEBUG)
    endif()
endif()

# ---------- Host Unit Tests ----------
if(RT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
