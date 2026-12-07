# RT-Thread-nano-HRPM

[中文文档](README_zh.md) | [HRPM Changelog & Audit](CHANGELOG_HRPM.md)

**RT-Thread-nano-HRPM** (**H**igh-**R**esolution **P**ower **M**anagement) is a CMake/SCons-ready, low-power optimized derivative of **RT-Thread Nano v3.1.5** featuring a portable MCU/HAL abstraction layer for ultra-low-power battery-powered embedded devices.

## Why HRPM?

Standard RT-Thread PM relies on SysTick while awake and switches to an RTC/LPTimer during DeepSleep, then compensates `rt_tick` upon wakeup. Across frequent sleep/wake cycles, clock-switching quantization accumulates timing drift—which degrades time-critical low-power applications such as synchronized wireless receive windows or precision periodic sampling.

**RT-Thread-nano-HRPM** eliminates sleep/wakeup tick compensation completely by driving the kernel timebase directly from a **Dual-LPTimer Relay** clocked continuously by a 32.768 kHz low-power crystal (LSE/XTL):

```text
  32.768 kHz LSE/XTL (prescaled to e.g. 4096 Hz -> ~0.244 ms resolution)
         │
         ├──► Base LPTimer (1 Hz auto-reload, always running)
         │      ├─ Maintains monotonic boot_sec + subsec (rt_tick_get())
         │      ├─ Drives Software RTC calendar & calendar alarms (rt_rtc_timer_*)
         │      └─ On target_sec: RELAYS by starting preloaded Wakeup LPTimer
         │
         └──► Wakeup LPTimer (one-shot, sub-second precision)
                ├─ Same-second timeout: starts immediately for remaining ticks
                ├─ Future-second timeout: preloaded, started by Base 1 Hz ISR
                └─ On expiry: wakes MCU from DeepSleep -> rt_timer_check()
```

## Key Features

- **Dual-LPTimer Relay Tickless Engine (`components/hrpm`)**:
  - Continuous monotonic high-resolution timebase across Active / LightSleep / DeepSleep—zero sleep/wakeup compensation drift.
  - Pending overflow IRQ compensation (`base_is_overflow_pending`) when interrupts are masked.
  - 32-bit tick wrap-around safe (~12.1 days at 4096 Hz) via signed modular delta arithmetic.
  - Clean MCU-agnostic HAL seam (`struct rt_hrpm_lptimer_ops`).
- **Event-Driven Kernel Timer (`src/timer.c`)**:
  - Replaces SysTick polling (`rt_timer_check` removed from SysTick) with hardware LPTimer event-driven expiration.
  - 32-bit wrap-around safe sorted insertion and expiry checks.
  - Full standard RT-Thread API compatibility (`rt_timer_*`, `rt_thread_delay`, `rt_thread_delay_until`, `rt_thread_mdelay`) plus calendar alarm timers (`rt_rtc_timer_*`).
  - Disable `RT_USING_HRPM` to fall back 100% to standard RT-Thread Nano v3.1.5 behavior.
- **Device-Free Nano PM 2.0 (`components/pm`)**:
  - Lightweight power management without `RT_USING_DEVICE` overhead.
  - Sleep mode refcount arbitration (`rt_pm_request` / `rt_pm_release`), tickless threshold check, device suspend rollback on error, and dynamic frequency scaling (`rt_pm_run_enter`).
  - Idle thread proactively yields (`rt_thread_yield()`) upon wakeup without waiting for SysTick.
- **Software RTC (`components/srtc`)**:
  - POSIX `struct tm` calendar, Unix/GPS epoch helpers, calendar alarm masks (second/minute/hour/day/weekday/month/year), and optional backup storage hooks.
- **CMake Build System & Cortex-M Support**:
  - Native CMake library target `rtthread::nano` supporting `cortex-m0`, `cortex-m0plus`, `cortex-m3`, `cortex-m4`, and `cortex-m7`.
  - Includes native host unit tests (`tests/`) verifying timer wrap-around, Dual-LPTimer relay, PM, and sRTC.

## Directory Structure

```text
RT-Thread-nano-HRPM/
├── CMakeLists.txt           # Root CMake defining rtthread::nano & host tests
├── cmake/                   # ARM GCC toolchain and binary output helpers
├── include/                 # RT-Thread Nano kernel headers
├── src/                     # RT-Thread Nano kernel sources (HRPM + standard fallback)
├── libcpu/arm/              # common, cortex-m0, cortex-m0plus, cortex-m3/m4/m7
├── components/
│   ├── hrpm/                # Portable Dual-LPTimer Relay core & HAL ops
│   ├── pm/                  # Device-free Nano PM 2.0
│   ├── srtc/                # Software RTC & calendar alarm calculation
│   └── finsh/               # Optional FinSH / msh shell
├── bsp/
│   ├── template/            # Portable MCU porting template & default rtconfig.h
│   └── hc32l19x/            # Reference HC32L19x (Cortex-M0+) port
├── tests/                   # Native host unit tests (CTest)
└── tools/gdb/               # GDB helper script for RT-Thread inspection
```

## Quick Start (CMake Integration)

1. Copy [`bsp/template/rtconfig.h`](bsp/template/rtconfig.h) to your project config directory and tune macros (`RT_TICK_PER_SECOND`, `RT_USING_HRPM`, `RT_USING_PM`, `RT_USING_SRTC`, etc.).
2. Implement `struct rt_hrpm_lptimer_ops` (see [`bsp/template/drv_lptimer_port.c`](bsp/template/drv_lptimer_port.c)) and `struct rt_pm_ops` (see [`bsp/template/drv_pm_port.c`](bsp/template/drv_pm_port.c)).
3. Add `RT-Thread-nano-HRPM` to your firmware `CMakeLists.txt`:

```cmake
set(RT_TARGET_CPU "cortex-m0plus")
set(RT_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/config")
set(RT_USING_HRPM ON)
set(RT_USING_PM   ON)
set(RT_USING_SRTC ON)

add_subdirectory(RT-Thread-nano-HRPM)
target_link_libraries(my_firmware PRIVATE rtthread::nano)
```

### Building Flashable HC32L19x Firmware ELF (Default Standalone Build)

Standalone builds automatically select `cmake/gcc-arm-none-eabi.cmake` and build the flashable **HC32L19x** reference firmware (`rtthread_hc32l19x.elf`, `.hex`, `.bin`):

```bash
cmake -S . -B build
cmake --build build
# Output: build/bsp/hc32l19x/rtthread_hc32l19x.{elf,hex,bin}

# Or build static library only for another Cortex-M core:
cmake -S . -B build-m4 -DRT_TARGET_CPU=cortex-m4
cmake --build build-m4
```

### Standalone SCons Build (RT-Thread Env Compatible)

This repository is also compatible with native RT-Thread **SCons** and **Kconfig** (`menuconfig`), including built-in `tools/` scripts:

```bash
# Build flashable HC32L19x ELF/HEX/BIN via SCons:
cd bsp/hc32l19x
scons -j4

# Or build portable template static library:
cd bsp/template
scons -j4
```

Or point an existing RT-Thread SCons BSP at this repository via `RTT_ROOT` and configure `RT_USING_HRPM`, `RT_USING_PM`, and `RT_USING_SRTC` in `menuconfig`.

### Running Native Host Unit Tests

```bash
cmake -S . -B build/tests -G Ninja -DRT_TARGET_CPU=none -DRT_BUILD_TESTS=ON
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure -V
```

## Porting Requirements

To port HRPM to any MCU (e.g., STM32L0/L4/U5, HC32L19x, GD32, nRF52):

1. **Two Low-Power Timers** clocked from a 32.768 kHz crystal at the same tick frequency (`RT_TICK_PER_SECOND`, e.g. `4096` or `1024`):
   - **Base LPTimer**: periodic auto-reload with 1 Hz overflow interrupt.
   - **Wakeup LPTimer**: one-shot mode, reloadable sub-second count.
2. **Interrupt Priority**: Base LPTimer IRQ must have higher priority than (or be checked before, if sharing an IRQ vector) Wakeup LPTimer IRQ.
3. **ISR Contract**: Always clear the hardware interrupt flag **before** invoking `rt_hrpm_base_timer_isr()` / `rt_hrpm_wakeup_timer_isr()`.
4. **Optional Hooks**:
   - Override `rt_hw_tick_increase_hook()` to feed vendor HAL ticks (e.g., STM32 `HAL_IncTick()` or HC32 `ddl_tick_increase()`).
   - Override `rt_hw_hard_fault_hook()` to plug in crash backtrace tools (e.g., CmBacktrace).
   - Override `rt_hw_console_timestamp()` with `RT_CONSOLE_ADD_TIMESTAMP` for automatic log timestamps.

## License

Licensed under the **Apache License 2.0** (see [LICENSE](LICENSE)), consistent with upstream [RT-Thread](https://github.com/RT-Thread/rt-thread).
