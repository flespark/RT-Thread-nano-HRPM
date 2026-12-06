/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Portable board initialization template for RT-Thread Nano HRPM.
 */

#include <rtthread.h>
#include <rthw.h>

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
extern const struct rt_hrpm_lptimer_ops *bsp_get_lptimer_ops(void);
#endif

#ifdef RT_USING_PM
#include <pm.h>
extern const struct rt_pm_ops *bsp_get_pm_ops(void);
#endif

#if defined(RT_USING_HEAP)
/* Replace with your MCU linker symbols or static heap buffer */
#define RT_HEAP_SIZE (4 * 1024)
static rt_uint8_t rt_heap[RT_HEAP_SIZE];
#endif

void rt_hw_board_init(void)
{
    /* 1. Initialize MCU clocks (including 32.768 kHz LSE/XTL for LPTimers) */
    /* TODO: bsp_clock_init(); */

#if defined(RT_USING_HEAP)
    rt_system_heap_init((void *)rt_heap, (void *)(rt_heap + sizeof(rt_heap)));
#endif

#ifdef RT_USING_HRPM
    /* 2. Initialize Dual-LPTimer Relay HRPM timebase */
    rt_hrpm_lptimer_init(bsp_get_lptimer_ops());
#endif

#ifdef RT_USING_PM
    /* 3. Initialize Nano PM 2.0 */
    rt_system_pm_init(bsp_get_pm_ops(), RT_PM_DEFAULT_TIMER_MASK);
#endif

    /* 4. Configure SysTick for active-mode time-slicing (optional when no same-prio round-robin) */
    /* TODO: SysTick_Config(SystemCoreClock / 1000); */

#ifdef RT_USING_COMPONENTS_INIT
    rt_components_board_init();
#endif
}

/**
 * SysTick ISR: drives thread time-slicing when awake (and optional vendor HAL tick hook).
 * In HRPM mode, kernel timers are driven by Wakeup LPTimer ISR rather than SysTick.
 */
void SysTick_Handler(void)
{
    rt_interrupt_enter();
    rt_tick_increase();
    rt_interrupt_leave();
}

/**
 * Console output backend (UART / SEGGER RTT / ITM).
 */
void rt_hw_console_output(const char *str)
{
    (void)str;
    /* TODO: send str to UART or SEGGER RTT */
}

#ifdef RT_CONSOLE_ADD_TIMESTAMP
const char *rt_hw_console_timestamp(void)
{
#ifdef RT_USING_HRPM
    return rt_hrpm_get_boot_timestamp();
#else
    return RT_NULL;
#endif
}
#endif
