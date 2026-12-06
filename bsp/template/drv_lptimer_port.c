/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Portable Dual-LPTimer HAL porting template for HRPM.
 *
 * Hardware requirements (e.g., STM32L0/L4/U5 LPTIM1+LPTIM2, HC32L19x LPTIM0+LPTIM1):
 *   - Base LPTimer: 16-bit auto-reload periodic timer clocked from 32.768 kHz crystal
 *     with prescaler giving ticks_per_sec (e.g., /8 = 4096 Hz), period = ticks_per_sec
 *     (overflows once per second at 1 Hz).
 *   - Wakeup LPTimer: 16-bit one-shot timer on the same 32.768 kHz clock & prescaler.
 *   - IRQ priority: Base LPTimer IRQ priority MUST be higher than (or checked before,
 *     if shared) Wakeup LPTimer IRQ so monotonic second counter updates first.
 */

#include <hrpm_lptimer.h>

#ifdef RT_USING_HRPM

static void _port_lptimer_init(rt_uint32_t ticks_per_sec)
{
    (void)ticks_per_sec;
    /*
     * TODO:
     * 1. Enable peripheral clocks for Base LPTimer & Wakeup LPTimer (32.768 kHz LSE/XTL).
     * 2. Configure Base LPTimer in periodic/auto-reload mode with period = ticks_per_sec
     *    (1 Hz overflow), enable its NVIC IRQ, and start it.
     * 3. Configure Wakeup LPTimer in one-shot mode at the same tick frequency,
     *    enable its NVIC IRQ, and keep it stopped.
     */
}

static rt_uint32_t _port_base_get_subsec(void)
{
    /*
     * TODO: Return current subsecond count in [0, ticks_per_sec - 1].
     * For up-counting from 0 to ARR: return LPTIM_BASE->CNT;
     * For reload-from-ARR to 0xFFFF (like HC32): return CNT - (65536 - ticks_per_sec);
     */
    return 0;
}

static rt_bool_t _port_base_is_overflow_pending(void)
{
    /* TODO: Return RT_TRUE if Base LPTimer overflow IRQ flag is currently set */
    return RT_FALSE;
}

static void _port_wakeup_stop(void)
{
    /* TODO: Stop Wakeup LPTimer, wait for register sync if required, clear pending flag */
}

static void _port_wakeup_preload(rt_uint32_t delay_ticks)
{
    (void)delay_ticks;
    /*
     * TODO: Load Wakeup LPTimer so that when started it expires after delay_ticks ticks
     * (when delay_ticks == 0, fire on the next 1 LPTimer tick).
     * Do NOT start the timer here.
     */
}

static void _port_wakeup_start(void)
{
    /* TODO: Start Wakeup LPTimer immediately */
}

static const struct rt_hrpm_lptimer_ops _template_lptimer_ops =
{
    .init                    = _port_lptimer_init,
    .base_get_subsec         = _port_base_get_subsec,
    .base_is_overflow_pending = _port_base_is_overflow_pending,
    .wakeup_stop             = _port_wakeup_stop,
    .wakeup_preload          = _port_wakeup_preload,
    .wakeup_start            = _port_wakeup_start,
    .bkup_access             = RT_NULL, /* Uses RAM fallback; override for RTC BKP/NVM */
};

const struct rt_hrpm_lptimer_ops *bsp_get_lptimer_ops(void)
{
    return &_template_lptimer_ops;
}

/*
 * Wire your MCU's hardware ISRs as follows:
 *
 * void BASE_LPTIMER_IRQHandler(void)
 * {
 *     if (base_lptimer_irq_is_set())
 *     {
 *         // IMPORTANT: clear hardware flag BEFORE calling rt_hrpm_base_timer_isr()
 *         base_lptimer_irq_clear();
 *         rt_interrupt_enter();
 *         rt_hrpm_base_timer_isr();
 *         rt_interrupt_leave();
 *     }
 * }
 *
 * void WAKEUP_LPTIMER_IRQHandler(void)
 * {
 *     if (wakeup_lptimer_irq_is_set())
 *     {
 *         // IMPORTANT: clear hardware flag BEFORE calling rt_hrpm_wakeup_timer_isr()
 *         wakeup_lptimer_irq_clear();
 *         rt_interrupt_enter();
 *         rt_hrpm_wakeup_timer_isr();
 *         rt_interrupt_leave();
 *     }
 * }
 */

#endif /* RT_USING_HRPM */
