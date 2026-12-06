/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <rtthread.h>
#include <rthw.h>
#include <hrpm_lptimer.h>

#ifdef RT_USING_SRTC
#include <srtc.h>
#endif

#ifdef RT_USING_HRPM

static const struct rt_hrpm_lptimer_ops *_hrpm_ops = RT_NULL;
static rt_bool_t _hrpm_ready = RT_FALSE;

/* Monotonic seconds elapsed since boot */
static volatile rt_uint32_t _boot_sec = 0;

/* Relay state for sub-second tick timeout */
static volatile rt_bool_t _tick_timeout_armed = RT_FALSE;
static volatile rt_uint32_t _tick_timeout_sec = 0;
static volatile rt_tick_t _next_timeout_tick = 0;

/* State for 1Hz calendar RTC timeout */
static volatile rt_bool_t _rtc_timeout_armed = RT_FALSE;
static volatile rt_uint32_t _rtc_timeout_boot_sec = 0;

/* Default RAM backup storage when HAL does not provide NVM/BKP registers */
#ifndef HRPM_RAM_BKUP_REG_COUNT
#define HRPM_RAM_BKUP_REG_COUNT 12
#endif
static rt_uint32_t _ram_bkup_regs[HRPM_RAM_BKUP_REG_COUNT];

/**
 * Read monotonic (sec, subsec) with pending-overflow adaptation.
 * Caller MUST hold interrupt lock.
 */
static struct rt_hrpm_time _get_boot_time_unlocked(void)
{
    struct rt_hrpm_time t;

    t.sec = _boot_sec;
    t.subsec = _hrpm_ops->base_get_subsec();

    /*
     * If interrupts are currently masked and the 1Hz Base LPTimer just overflowed,
     * _boot_sec has not been incremented yet while CNT has wrapped back near 0.
     * Compensate by incrementing sec and re-reading subsec.
     */
    if (_hrpm_ops->base_is_overflow_pending != RT_NULL &&
        _hrpm_ops->base_is_overflow_pending() == RT_TRUE)
    {
        t.sec++;
        t.subsec = _hrpm_ops->base_get_subsec();
    }

    if (t.subsec >= HRPM_LPTIMER_TICKS_PER_SECOND)
    {
        t.subsec = HRPM_LPTIMER_TICKS_PER_SECOND - 1U;
    }

    return t;
}

rt_err_t rt_hrpm_lptimer_init(const struct rt_hrpm_lptimer_ops *ops)
{
    rt_base_t level;

    if (ops == RT_NULL ||
        ops->init == RT_NULL ||
        ops->base_get_subsec == RT_NULL ||
        ops->wakeup_stop == RT_NULL ||
        ops->wakeup_preload == RT_NULL ||
        ops->wakeup_start == RT_NULL)
    {
        return -RT_EINVAL;
    }

    level = rt_hw_interrupt_disable();
    _hrpm_ops = ops;
    _boot_sec = 0;
    _tick_timeout_armed = RT_FALSE;
    _tick_timeout_sec = 0;
    _next_timeout_tick = 0;
    _rtc_timeout_armed = RT_FALSE;
    _rtc_timeout_boot_sec = 0;
    _hrpm_ready = RT_FALSE;
    rt_hw_interrupt_enable(level);

    _hrpm_ops->init(HRPM_LPTIMER_TICKS_PER_SECOND);

#ifdef RT_USING_SRTC
    rt_rtc_srtc_init();
#endif

    level = rt_hw_interrupt_disable();
    _hrpm_ready = RT_TRUE;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
}

rt_bool_t rt_hrpm_lptimer_is_ready(void)
{
    return _hrpm_ready;
}

struct rt_hrpm_time rt_hrpm_get_boot_time(void)
{
    struct rt_hrpm_time t = {0, 0};
    rt_base_t level;

    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return t;
    }

    level = rt_hw_interrupt_disable();
    t = _get_boot_time_unlocked();
    rt_hw_interrupt_enable(level);

    return t;
}

rt_tick_t rt_hrpm_get_tick(void)
{
    struct rt_hrpm_time t = rt_hrpm_get_boot_time();
    return (rt_tick_t)(t.sec * HRPM_LPTIMER_TICKS_PER_SECOND + t.subsec);
}

rt_uint32_t rt_hrpm_get_boot_sec(void)
{
    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return 0;
    }
    return rt_hrpm_get_boot_time().sec;
}

rt_uint32_t rt_hrpm_get_boot_ms(void)
{
    struct rt_hrpm_time t = rt_hrpm_get_boot_time();
    rt_uint32_t sub_ms = (t.subsec * 1000U + (HRPM_LPTIMER_TICKS_PER_SECOND / 2U))
                         / HRPM_LPTIMER_TICKS_PER_SECOND;
    return t.sec * 1000U + sub_ms;
}

#define HRPM_TIMESTAMP_BUF_SIZE 11 /* "SSSSS.mmm \0" */

const char *rt_hrpm_get_boot_timestamp(void)
{
    static char timestamp[HRPM_TIMESTAMP_BUF_SIZE] = "    0.000 ";
    static rt_uint32_t last_sec = 0;
    struct rt_hrpm_time t = rt_hrpm_get_boot_time();
    rt_uint32_t sec = t.sec;
    rt_uint32_t ms;
    rt_uint32_t digit;

    if (sec != last_sec)
    {
        int idx = 4;
        rt_uint32_t s = sec % 100000U;
        last_sec = sec;

        do
        {
            timestamp[idx--] = (char)('0' + (s % 10U));
            s /= 10U;
        } while (s > 0U && idx >= 0);

        while (idx >= 0)
        {
            timestamp[idx--] = ' ';
        }
    }

    ms = (t.subsec * 1000U) / HRPM_LPTIMER_TICKS_PER_SECOND;
    if (ms > 999U)
    {
        ms = 999U;
    }
    digit = ms / 100U;
    timestamp[6] = (char)('0' + digit);
    ms -= digit * 100U;
    digit = ms / 10U;
    timestamp[7] = (char)('0' + digit);
    timestamp[8] = (char)('0' + (ms - digit * 10U));

    return timestamp;
}

rt_err_t rt_hrpm_set_tick_timeout(rt_tick_t timeout_tick)
{
    rt_base_t level;
    struct rt_hrpm_time now;
    rt_tick_t current_tick;
    rt_int32_t delta;

    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return -RT_ERROR;
    }

    level = rt_hw_interrupt_disable();

    _hrpm_ops->wakeup_stop();
    _tick_timeout_armed = RT_FALSE;
    _next_timeout_tick = timeout_tick;

    now = _get_boot_time_unlocked();
    current_tick = (rt_tick_t)(now.sec * HRPM_LPTIMER_TICKS_PER_SECOND + now.subsec);

    /*
     * Signed modular delta safely handles 32-bit tick wrap-around (every ~12.1 days
     * at 4096 Hz) as well as timeouts that already expired in the current or a prior second.
     */
    delta = (rt_int32_t)(timeout_tick - current_tick);

    if (delta <= 0)
    {
        /* Already expired: trigger Wakeup LPTimer on next tick */
        _hrpm_ops->wakeup_preload(0U);
        _hrpm_ops->wakeup_start();
    }
    else
    {
        /*
         * delta is in [1, 0x7FFFFFFF] and now.subsec < HRPM_LPTIMER_TICKS_PER_SECOND (<= 65536),
         * so now.subsec + (rt_uint32_t)delta never overflows 32 bits.
         */
        rt_uint32_t total_subsec = now.subsec + (rt_uint32_t)delta;
        rt_uint32_t target_sec = now.sec + (total_subsec / HRPM_LPTIMER_TICKS_PER_SECOND);
        rt_uint32_t target_subsec = total_subsec % HRPM_LPTIMER_TICKS_PER_SECOND;

        if (target_sec == now.sec)
        {
            /* Expires within current second: start one-shot wakeup timer immediately */
            _hrpm_ops->wakeup_preload((rt_uint32_t)delta);
            _hrpm_ops->wakeup_start();
        }
        else
        {
            /*
             * Expires in a future second: preload subsecond count and arm relay so
             * rt_hrpm_base_timer_isr() starts Wakeup LPTimer on target_sec.
             */
            _tick_timeout_sec = target_sec;
            _tick_timeout_armed = RT_TRUE;
            _hrpm_ops->wakeup_preload(target_subsec);
        }
    }

    rt_hw_interrupt_enable(level);
    return RT_EOK;
}

rt_err_t rt_hrpm_clear_tick_timeout(void)
{
    rt_base_t level;

    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return -RT_ERROR;
    }

    level = rt_hw_interrupt_disable();
    _hrpm_ops->wakeup_stop();
    _tick_timeout_armed = RT_FALSE;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
}

rt_tick_t rt_hrpm_get_tick_timeout(void)
{
    return _next_timeout_tick;
}

rt_err_t rt_hrpm_set_rtc_timeout(rt_uint32_t target_epoch_sec)
{
#ifdef RT_USING_SRTC
    rt_base_t level;
    rt_uint32_t now_epoch;
    rt_int32_t sec_delta;

    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return -RT_ERROR;
    }

    level = rt_hw_interrupt_disable();
    now_epoch = rt_rtc_get_epoch_sec();
    sec_delta = (rt_int32_t)(target_epoch_sec - now_epoch);

    if (sec_delta <= 0)
    {
        /* Already due: fire on next 1Hz tick */
        _rtc_timeout_boot_sec = _boot_sec + 1U;
    }
    else
    {
        _rtc_timeout_boot_sec = _get_boot_time_unlocked().sec + (rt_uint32_t)sec_delta;
    }
    _rtc_timeout_armed = RT_TRUE;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
#else
    (void)target_epoch_sec;
    return -RT_ENOSYS;
#endif
}

rt_err_t rt_hrpm_clear_rtc_timeout(void)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    _rtc_timeout_armed = RT_FALSE;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
}

rt_err_t rt_hrpm_bkup_access(rt_uint32_t reg, rt_uint8_t is_read, rt_uint32_t *val)
{
    if (val == RT_NULL)
    {
        return -RT_EINVAL;
    }

    if (_hrpm_ops != RT_NULL && _hrpm_ops->bkup_access != RT_NULL)
    {
        return _hrpm_ops->bkup_access(reg, is_read, val);
    }

    if (reg >= HRPM_RAM_BKUP_REG_COUNT)
    {
        return -RT_EINVAL;
    }

    if (is_read)
    {
        *val = _ram_bkup_regs[reg];
    }
    else
    {
        _ram_bkup_regs[reg] = *val;
    }

    return RT_EOK;
}

void rt_hrpm_base_timer_isr(void)
{
    if (!_hrpm_ready || _hrpm_ops == RT_NULL)
    {
        return;
    }

    _boot_sec++;

#ifdef RT_USING_SRTC
    rt_rtc_srtc_sec_tick();
#endif

    /* Relay to Wakeup LPTimer when target second arrives */
    if (_tick_timeout_armed && (rt_int32_t)(_boot_sec - _tick_timeout_sec) >= 0)
    {
        _tick_timeout_armed = RT_FALSE;
        _hrpm_ops->wakeup_start();
    }

#ifdef RT_USING_SRTC
    if (_rtc_timeout_armed && (rt_int32_t)(_boot_sec - _rtc_timeout_boot_sec) >= 0)
    {
        _rtc_timeout_armed = RT_FALSE;
        rt_rtc_timer_check();
    }
#endif
}

void rt_hrpm_wakeup_timer_isr(void)
{
    if (!_hrpm_ready)
    {
        return;
    }

    rt_timer_check();
}

#endif /* RT_USING_HRPM */
