/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * High-Resolution Power Management (HRPM) Dual-LPTimer Relay Engine.
 *
 * Architecture:
 *   - Base LPTimer (1Hz periodic, free-running): counts [0, TICKS_PER_SECOND - 1]
 *     from a 32.768 kHz low-power crystal oscillator (LSE/XTL). Each 1Hz overflow
 *     increments the monotonic second counter and optionally ticks the software RTC.
 *   - Wakeup LPTimer (one-shot): counts at the same tick frequency to wake the MCU
 *     at sub-second precision. For timeouts in a future second, the Base LPTimer
 *     1Hz ISR relays control by starting the preloaded Wakeup LPTimer on the exact
 *     target second.
 *
 * Because the timebase runs continuously across Active/Sleep/DeepSleep modes,
 * no SysTick-to-LPTimer tick compensation is needed upon wakeup.
 */

#ifndef __HRPM_LPTIMER_H__
#define __HRPM_LPTIMER_H__

#include <rtdef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HRPM_LPTIMER_TICKS_PER_SECOND
#define HRPM_LPTIMER_TICKS_PER_SECOND   RT_TICK_PER_SECOND
#endif

/**
 * Monotonic system time in seconds + subsecond LPTimer ticks.
 * Range: ~136 years (uint32_t seconds).
 */
struct rt_hrpm_time
{
    rt_uint32_t sec;
    rt_uint32_t subsec;
};

/**
 * MCU-specific Dual-LPTimer HAL operations.
 *
 * Board ports implement this interface and register it via rt_hrpm_lptimer_init().
 */
struct rt_hrpm_lptimer_ops
{
    /**
     * Initialize Base (1Hz periodic) and Wakeup (one-shot) LPTimers.
     * Base LPTimer must be started and running at ticks_per_sec Hz with 1Hz overflow IRQ.
     * Wakeup LPTimer must be configured at ticks_per_sec Hz in one-shot mode, initially stopped.
     */
    void (*init)(rt_uint32_t ticks_per_sec);

    /**
     * Read current subsecond tick count of Base LPTimer in [0, ticks_per_sec - 1].
     */
    rt_uint32_t (*base_get_subsec)(void);

    /**
     * Optional: return RT_TRUE if Base LPTimer 1Hz overflow interrupt flag is pending
     * (used to compensate when interrupts are temporarily masked).
     */
    rt_bool_t (*base_is_overflow_pending)(void);

    /**
     * Stop Wakeup LPTimer and ensure hardware register synchronization is complete
     * before a subsequent preload.
     */
    void (*wakeup_stop)(void);

    /**
     * Preload Wakeup LPTimer to fire after delay_ticks ticks (0 <= delay_ticks <= ticks_per_sec)
     * without starting it. delay_ticks == 0 must fire on the next 1 LPTimer tick.
     */
    void (*wakeup_preload)(rt_uint32_t delay_ticks);

    /**
     * Start the preloaded Wakeup LPTimer immediately.
     */
    void (*wakeup_start)(void);

    /**
     * Optional: backup register / NVM access for software RTC persistence.
     * @param reg     Backup register index
     * @param is_read Non-zero to read into *val, 0 to write *val
     * @param val     Pointer to value
     * @return RT_EOK on success
     */
    rt_err_t (*bkup_access)(rt_uint32_t reg, rt_uint8_t is_read, rt_uint32_t *val);
};

/* ---------- Initialization & Registration ---------- */

rt_err_t rt_hrpm_lptimer_init(const struct rt_hrpm_lptimer_ops *ops);
rt_bool_t rt_hrpm_lptimer_is_ready(void);

/* ---------- Tick / Millisecond Conversions ---------- */

rt_inline rt_tick_t rt_hrpm_ms_to_tick(rt_uint32_t ms)
{
    rt_tick_t tick = (rt_tick_t)((ms / 1000U) * HRPM_LPTIMER_TICKS_PER_SECOND);
    rt_uint32_t rem = (ms % 1000U) * HRPM_LPTIMER_TICKS_PER_SECOND;
    tick += (rt_tick_t)((rem + 500U) / 1000U);
    if (ms > 0U && tick == 0U)
    {
        tick = 1U;
    }
    return tick;
}

rt_inline rt_uint32_t rt_hrpm_tick_to_ms(rt_tick_t ticks)
{
    rt_uint32_t ms = (ticks / HRPM_LPTIMER_TICKS_PER_SECOND) * 1000U;
    rt_uint32_t rem = (ticks % HRPM_LPTIMER_TICKS_PER_SECOND) * 1000U;
    ms += (rem + (HRPM_LPTIMER_TICKS_PER_SECOND / 2U)) / HRPM_LPTIMER_TICKS_PER_SECOND;
    return ms;
}

/* ---------- Time Queries ---------- */

struct rt_hrpm_time rt_hrpm_get_boot_time(void);
rt_tick_t rt_hrpm_get_tick(void);
rt_uint32_t rt_hrpm_get_boot_sec(void);
rt_uint32_t rt_hrpm_get_boot_ms(void);
const char *rt_hrpm_get_boot_timestamp(void);

/* ---------- Timeout Scheduling (used by kernel timer) ---------- */

rt_err_t rt_hrpm_set_tick_timeout(rt_tick_t timeout_tick);
rt_err_t rt_hrpm_clear_tick_timeout(void);
rt_tick_t rt_hrpm_get_tick_timeout(void);

rt_err_t rt_hrpm_set_rtc_timeout(rt_uint32_t target_epoch_sec);
rt_err_t rt_hrpm_clear_rtc_timeout(void);

/* ---------- Backup Storage Abstraction ---------- */

rt_err_t rt_hrpm_bkup_access(rt_uint32_t reg, rt_uint8_t is_read, rt_uint32_t *val);

/* ---------- Hardware ISR Entry Points ---------- */

/**
 * Call from the Base (1Hz) LPTimer overflow ISR AFTER clearing the hardware IRQ flag.
 * NOTE: The hardware IRQ flag MUST be cleared before calling this function so that
 * base_is_overflow_pending() accurately reflects any newly arrived overflow.
 */
void rt_hrpm_base_timer_isr(void);

/**
 * Call from the Wakeup (one-shot) LPTimer overflow ISR AFTER clearing the hardware IRQ flag.
 * NOTE: The hardware IRQ flag MUST be cleared before calling this function so that
 * re-arming a near-future timer inside callbacks never loses its interrupt.
 */
void rt_hrpm_wakeup_timer_isr(void);

#ifdef __cplusplus
}
#endif

#endif /* __HRPM_LPTIMER_H__ */
