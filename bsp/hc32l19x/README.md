# HC32L19x Reference BSP Port

Reference port for **HDSC HC32L19x (ARM Cortex-M0+)** demonstrating Dual-LPTimer HRPM and Nano PM 2.0 integration.

## Files

- `drv_lptimer_hc32.h` / `drv_lptimer_hc32.c`: Implements `struct rt_hrpm_lptimer_ops` using `M0P_LPTIMER0` (Mode 2 auto-reload, 1 Hz) and `M0P_LPTIMER1` (Mode 1 one-shot), clocked by 32.768 kHz XTL with `/8` prescaler (`4096 Hz`, ~0.244 ms resolution).
- `drv_pm_hc32.c`: Implements `struct rt_pm_ops` for `PM_SLEEP_MODE_LIGHT` (`Lpm_GotoSleep`), `PM_SLEEP_MODE_DEEP` (`Lpm_GotoDeepSleep`), and dynamic RCH clock scaling (24 MHz / 4 MHz).
- `board.c`: Initializes 24 MHz RCH, 32.768 kHz XTL, heap, HRPM LPTimer, and bridges HC32 DDL tick via `rt_hw_tick_increase_hook()`.

## Integration Notes

This folder requires your project's HC32L19x DDL headers (`hc32l19x.h`, `sysctrl.h`, `lptim.h`, `lpm.h`, `flash.h`, `ddl.h`). Add these source files to your firmware target alongside `rtthread::nano` with `RT_TARGET_CPU=cortex-m0plus`.
