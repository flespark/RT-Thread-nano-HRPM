# HRPM Changelog & Technical Summary

This document summarizes all modifications and hardening improvements in **RT-Thread-nano-HRPM** relative to official **RT-Thread Nano v3.1.5**.

## 1. Core Architectural Enhancements vs RT-Thread Nano v3.1.5

### Dual-LPTimer Relay Timebase (`components/hrpm/`)
- Introduced a portable Dual-LPTimer Relay engine (`hrpm_lptimer.h` / `hrpm_lptimer.c`) backed by a minimal MCU-agnostic `struct rt_hrpm_lptimer_ops` interface.
- **Base LPTimer** runs continuously at 1 Hz auto-reload from 32.768 kHz LSE/XTL, tracking monotonic seconds + subsecond ticks (`RT_TICK_PER_SECOND` Hz, e.g. 4096 Hz).
- **Wakeup LPTimer** runs in one-shot mode for sub-second wakeup; for future-second timeouts, `rt_hrpm_base_timer_isr()` relays control by starting the preloaded Wakeup LPTimer on the exact target second.
- Unified kernel `rt_tick_t` directly to the HRPM LPTimer tick frequency so `rt_tick_get()`, `rt_timer_*`, `rt_thread_delay*()`, IPC timeouts, and `pm.c` share a single unit with zero tick-to-ms conversion loss.

### Event-Driven Kernel Timers & Wrap-Around Fix (`src/timer.c`, `src/clock.c`)
- Removed `rt_timer_check()` from `rt_tick_increase()` when `RT_USING_HRPM` is enabled; hard timers are driven directly by Wakeup LPTimer ISR.
- Replaced skip-list polling in HRPM mode with an event-driven sorted list using signed modular arithmetic (`(rt_int32_t)(a - b)`) for 32-bit tick wrap-around safety.
- Synchronizes hardware Wakeup LPTimer once after processing all concurrently expired timers in `rt_timer_check()`.
- Added optional calendar alarm timers (`rt_rtc_timer_*`) guarded by `RT_USING_SRTC`.
- Preserved full standard RT-Thread API compatibility (`rt_timer_*`, `rt_thread_delay`, `rt_thread_delay_until`, `rt_thread_mdelay`) and 100% standard Nano v3.1.5 fallback when `RT_USING_HRPM` is disabled.

### Device-Free Nano PM 2.0 (`components/pm/`)
- Adapted RT-Thread PM 2.0 to RT-Thread Nano without `RT_USING_DEVICE`, using an intrusive singly-linked list (`struct rt_device_pm`) for peripheral suspend/resume/frequency_change callbacks.
- Added proactive `rt_thread_yield()` after `rt_system_power_manager()` in `src/idle.c` so woken threads execute immediately without waiting for the next SysTick.

### Software RTC (`components/srtc/`)
- Added lightweight POSIX `struct tm` software calendar, Unix/GPS epoch conversion, calendar alarm next-fire calculation, and optional backup register abstraction.

### Kernel, Build & Port Enhancements
- `src/kservice.c`: Enabled `RT_PRINTF_LONGLONG` by default (opt-out via `RT_PRINTF_DISABLE_LONGLONG`) and added optional `RT_CONSOLE_ADD_TIMESTAMP` weak hook (`rt_hw_console_timestamp()`).
- `src/clock.c`: Added weak `rt_hw_tick_increase_hook()` for vendor HAL/DDL tick integration without polluting kernel sources.
- `src/scheduler.c`: Added `rt_need_schedule()` helper.
- `libcpu/arm/cortex-m0plus/`: Added Cortex-M0+ port and weak `rt_hw_hard_fault_hook()` (for plugging in custom crash handlers without vendor headers).
- Added dual build support: reusable CMake (`CMakeLists.txt`, `cmake/`) and native RT-Thread SCons/Kconfig (`tools/`, `SConscript`, `Kconfig`).

---

## 2. Robustness & Compatibility Hardening

| Area | Design & Hardening Detail |
|---|---|
| **HAL Decoupling** | Zero vendor/MCU/third-party headers in kernel, components, and libcpu. Hardware bindings are isolated behind `struct rt_hrpm_lptimer_ops`, `struct rt_pm_ops`, `rt_hw_tick_increase_hook()`, `rt_hw_hard_fault_hook()`, and `rt_hw_console_timestamp()`. |
| **32-Bit Wrap Boundary** | Uses signed modular `delta = (rt_int32_t)(timeout_tick - current_tick)` in `rt_hrpm_set_tick_timeout()`, handling the ~12.1-day 32-bit wrap boundary (at 4096 Hz) and already-expired timeouts from prior seconds without losing wakeups. |
| **ISR Re-entrancy** | Avoids shared mutable scratch structs in `hrpm_lptimer.c`; protects read-with-pending-overflow adaptation under interrupt lock and tracks armed state via explicit boolean flags. |
| **PM Arbitration & Safety** | Uses unified kernel tick units in threshold comparison, arbitrates `pm->modes[]` refcounts via `_pm_select_sleep_mode()`, saves/restores interrupt mask level, rolls back partial device suspend on failure, and supports sleeping with an empty timer list. |
| **Timer Guards & Atomicity** | Separates `RT_USING_TIMER_SOFT` and `RT_USING_SRTC` guards in `src/timer.c`; performs active-timer removal and re-insertion atomically under `rt_hw_interrupt_disable()`. |
| **sRTC Calendar Accuracy** | Handles leap years (`year + 1900`), cross-year comparisons, full 0..23h validation, bit-indexed `rt_rtc_get_local_time_sp()`, wrap-around for hour/minute/second/weekday/day alarms, distinct backup register enum indices, and `rt_rtc_set_local_time()`. |
| **Toolchain Compatibility** | Fixes `cmd_free()` `rt_memory_info()` pointer types in `components/finsh/msh.c` for GCC 15 (`-Wincompatible-pointer-types`), and guards `list_thread()` in Cortex-M0/M0+ `cpuport.c` with `MSH_USING_BUILT_IN_COMMANDS`. |
