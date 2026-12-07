# HC32L19x Reference BSP (Flashable Firmware)

Self-contained reference BSP for **HDSC HC32L19x (ARM Cortex-M0+)** demonstrating Dual-LPTimer HRPM, Nano PM 2.0, and Software RTC, bundled with the HC32L19x HAL/DDL library, Cortex-M0+ CMSIS headers, GCC startup file, and linker script.

## Structure

- `applications/main.c`: Minimal HRPM demo (periodic tick timer + sRTC calendar alarm + automatic DeepSleep).
- `board.c`: 24 MHz RCH + 32.768 kHz XTL clock init, UART1 console (`PA02` 115200 8N1), heap init (starting after `.stack` at `_estack`), HRPM init, and DDL tick bridge via `rt_hw_tick_increase_hook()`.
- `drv_lptimer_hc32.{h,c}`: `struct rt_hrpm_lptimer_ops` using `M0P_LPTIMER0` (1 Hz auto-reload) + `M0P_LPTIMER1` (one-shot), 32.768 kHz XTL `/8` (`4096 Hz`).
- `drv_pm_hc32.c`: `struct rt_pm_ops` for LightSleep / DeepSleep and 24 MHz / 4 MHz RCH scaling.
- `libraries/`: HC32L19x DDL drivers, minimal Cortex-M0+ CMSIS headers, GCC startup (`startup_hc32l19x.s`), and RT-Thread linker script (`HC32L196PC_GCC_RTT.ld`).

## Build Flashable ELF / HEX / BIN

### Option 1: From Repository Root (CMake)

```bash
cmake -S . -B build
cmake --build build
# Outputs: build/bsp/hc32l19x/rtthread_hc32l19x.{elf,hex,bin}
```

### Option 2: Standalone from `bsp/hc32l19x` (CMake)

```bash
cmake -S bsp/hc32l19x -B build-hc32
cmake --build build-hc32
```

### Option 3: Standalone SCons

```bash
cd bsp/hc32l19x
scons -j4
# Outputs: rtthread_hc32l19x.{elf,hex,bin}
```
