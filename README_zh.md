# RT-Thread-nano-HRPM

[English](README.md) | [修改与审计清单](CHANGELOG_HRPM.md)

**RT-Thread-nano-HRPM**（**H**igh-**R**esolution **P**ower **M**anagement，高精度低功耗电源管理版）是基于官方 **RT-Thread Nano v3.1.5** 深度优化、同时支持 **CMake** 与原生 **SCons / Kconfig** 的轻量级实时操作系统，专为超低功耗电池供电嵌入式场景设计，提供标准、可移植的硬件抽象层。

## 为什么设计 HRPM？

标准 RT-Thread PM 在运行态使用 SysTick 计时，进入 DeepSleep 时切换至 RTC/LPTimer，唤醒后再补偿 `rt_tick`。在频繁休眠/唤醒场景下，时钟源切换与取整会导致系统 tick 累积漂移，对于低功耗无线定时窗口、高精度周期采样等严苛时序场景会产生明显误差。

**RT-Thread-nano-HRPM** 采用由 32.768 kHz 低速晶振（LSE/XTL）持续驱动的 **双 LPTimer 接力架构**，彻底消除休眠唤醒 tick 补偿误差：

```text
  32.768 kHz LSE/XTL（分频如 /8 = 4096 Hz -> 约 0.244 ms 分辨率）
         │
         ├──► Base LPTimer（1 Hz 自动重载，永不停歇）
         │      ├─ 维护单调递增 boot_sec + 亚秒 subsec（rt_tick_get() 直接读取）
         │      ├─ 驱动软 RTC 日历与日历闹钟定时器（rt_rtc_timer_*）
         │      └─ 到达目标秒时，在 1 Hz 中断中「接力」启动预装载好的 Wakeup LPTimer
         │
         └──► Wakeup LPTimer（单次定时，亚秒级精度唤醒）
                ├─ 同秒内超时：直接装载剩余 tick 并立即启动
                ├─ 跨秒超时：预装载目标亚秒值，等待 Base LPTimer 1 Hz 中断接力启动
                └─ 溢出触发：从 DeepSleep 精准唤醒 MCU -> rt_timer_check()
```

## 核心特性

- **双 LPTimer 接力高精度 Tickless 引擎（`components/hrpm`）**
  - Active / LightSleep / DeepSleep 全程统一时基，零休眠唤醒补偿误差。
  - 支持关中断期间的 1 Hz 溢出待处理补偿（`base_is_overflow_pending`）。
  - 基于有符号模差运算，彻底解决 32-bit tick 回绕边界（4096 Hz 下约 12.1 天）与过期超时问题。
  - 通过 `struct rt_hrpm_lptimer_ops` 抽象硬件操作，零芯片厂商头文件耦合。
- **硬件事件驱动内核定时器（`src/timer.c`）**
  - 移除 SysTick 中的 `rt_timer_check()` 轮询，改由 Wakeup LPTimer 硬件中断按需触发。
  - 排序插入与超时检测全程 32-bit 回绕安全；同 tick 保持 FIFO 顺序；原子加锁保护。
  - 保持标准 RT-Thread API 兼容（`rt_timer_*`、`rt_thread_delay`、`rt_thread_delay_until`、`rt_thread_mdelay`），同时新增软 RTC 日历闹钟定时器（`rt_rtc_timer_*`）。
  - 关闭 `RT_USING_HRPM` 后可 100% 回退为标准 RT-Thread Nano v3.1.5。
- **去 Device 框架依赖的轻量 Nano PM 2.0（`components/pm`）**
  - 无需开启 `RT_USING_DEVICE`，通过侵入式单链表管理设备休眠/恢复/调频回调。
  - 完整支持睡眠模式引用计数仲裁（`rt_pm_request` / `rt_pm_release`）、Tickless 阈值判断、设备 suspend 失败自动回滚与空定时器链表休眠。
  - Idle 线程唤醒后主动 `rt_thread_yield()`，无需等待下一次 SysTick。
- **软件 RTC（`components/srtc`）**
  - 提供 POSIX `struct tm` 日历、Unix/GPS 时间戳换算、多粒度闹钟掩码（相对秒、秒/分/时/日/星期/月/年）及可选掉电备份存储接口。
- **CMake 构建与多核支持**
  - 提供可复用的 `rtthread::nano` CMake Target，内置 `cortex-m0`、`cortex-m0plus`、`cortex-m3`、`cortex-m4`、`cortex-m7` 移植。
  - 内置宿主机单元测试（`tests/`），可直接在 macOS/Linux 上验证双 LPTimer 接力、12.1 天回绕、PM 仲裁及 sRTC 逻辑。

## 目录结构

```text
RT-Thread-nano-HRPM/
├── CMakeLists.txt           # 根 CMake，导出 rtthread::nano 与宿主机测试
├── cmake/                   # ARM GCC 交叉工具链与 hex/bin 生成辅助
├── include/                 # RT-Thread Nano 内核头文件
├── src/                     # RT-Thread Nano 内核源码（支持 HRPM 与标准回退）
├── libcpu/arm/              # common, cortex-m0, cortex-m0plus, cortex-m3/m4/m7
├── components/
│   ├── hrpm/                # MCU 无关的双 LPTimer 接力核心与 HAL ops
│   ├── pm/                  # 无 Device 依赖的轻量 Nano PM 2.0
│   ├── srtc/                # 软 RTC 与日历闹钟计算
│   └── finsh/               # 可选 FinSH / msh 命令行组件
├── bsp/
│   ├── template/            # 通用 MCU 移植模板与默认 rtconfig.h
│   └── hc32l19x/            # HC32L19x (Cortex-M0+) 参考移植
├── tests/                   # 宿主机单元测试（CTest）
└── tools/gdb/               # RT-Thread GDB 调试辅助脚本
```

## 快速接入（CMake）

1. 复制 [`bsp/template/rtconfig.h`](bsp/template/rtconfig.h) 到你的工程配置目录，按需调整 `RT_TICK_PER_SECOND`、`RT_USING_HRPM`、`RT_USING_PM`、`RT_USING_SRTC` 等宏。
2. 实现 `struct rt_hrpm_lptimer_ops`（参考 [`bsp/template/drv_lptimer_port.c`](bsp/template/drv_lptimer_port.c) 或 [`bsp/hc32l19x/drv_lptimer_hc32.c`](bsp/hc32l19x/drv_lptimer_hc32.c)）与 `struct rt_pm_ops`。
3. 在工程 `CMakeLists.txt` 中引入：

```cmake
set(RT_TARGET_CPU "cortex-m0plus")
set(RT_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/config")
set(RT_USING_HRPM ON)
set(RT_USING_PM   ON)
set(RT_USING_SRTC ON)

add_subdirectory(RT-Thread-nano-HRPM)
target_link_libraries(my_firmware PRIVATE rtthread::nano)
```

### 编译可直接烧录的 HC32L19x 固件 ELF（默认独立构建）

独立构建时会自动选用 `cmake/gcc-arm-none-eabi.cmake` 工具链，并默认编译出可直接烧录的 **HC32L19x** 参考固件（`rtthread_hc32l19x.elf` / `.hex` / `.bin`）：

```bash
cmake -S . -B build
cmake --build build
# 产物：build/bsp/hc32l19x/rtthread_hc32l19x.{elf,hex,bin}

# 或为其他 Cortex-M 内核单独编译静态库：
cmake -S . -B build-m4 -DRT_TARGET_CPU=cortex-m4
cmake --build build-m4
```

### 原生 SCons / Kconfig 构建（兼容 RT-Thread Env）

本仓库同时内置完整 `tools/`、`SConscript` 与 `Kconfig`，支持独立执行 `scons` 编译或直接作为外部 RT-Thread BSP 的 `RTT_ROOT`：

```bash
# 直接通过 SCons 编译可烧录的 HC32L19x ELF/HEX/BIN：
cd bsp/hc32l19x
scons -j4

# 或编译通用移植模板静态库：
cd bsp/template
scons -j4
```

也可以在 RT-Thread Env 中通过 `menuconfig` 勾选配置 `RT_USING_HRPM`、`RT_USING_PM`、`RT_USING_SRTC` 等选项。

### 运行宿主机单元测试

```bash
cmake -S . -B build/tests -G Ninja -DRT_TARGET_CPU=none -DRT_BUILD_TESTS=ON
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure -V
```

## 移植要点

1. **硬件资源**：需要 2 个由 32.768 kHz 晶振驱动、同频（如 4096 Hz 或 1024 Hz）的低功耗定时器（Base 1 Hz 自动重载 + Wakeup 单次定时）。
2. **中断优先级**：Base LPTimer 中断优先级必须高于 Wakeup LPTimer（若共用同一中断向量，须先检查 Base 标志）。
3. **清标志顺序**：进入硬件中断后，必须**先清除硬件中断标志**，再调用 `rt_hrpm_base_timer_isr()` / `rt_hrpm_wakeup_timer_isr()`。
4. **可扩展弱钩子**：
   - `rt_hw_tick_increase_hook()`：用于驱动厂商 HAL tick（如 STM32 `HAL_IncTick()`、HC32 `ddl_tick_increase()`）。
   - `rt_hw_hard_fault_hook()`：用于挂载异常回溯组件（如 CmBacktrace）。
   - `rt_hw_console_timestamp()`：开启 `RT_CONSOLE_ADD_TIMESTAMP` 后为 `rt_kprintf` 自动添加行首时间戳。

## 开源协议

本项目遵循 **Apache License 2.0** 协议（见 [LICENSE](LICENSE)），与上游 [RT-Thread](https://github.com/RT-Thread/rt-thread) 保持一致。
