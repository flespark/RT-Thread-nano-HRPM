/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2006-03-12     Bernard      first version
 * 2006-05-27     Bernard      add support for same priority thread schedule
 * 2006-08-10     Bernard      remove the last rt_schedule in rt_tick_increase
 * 2010-03-08     Bernard      remove rt_passed_second
 * 2010-05-20     Bernard      fix the tick exceeds the maximum limits
 * 2010-07-13     Bernard      fix rt_tick_from_millisecond issue found by kuronca
 * 2011-06-26     Bernard      add rt_tick_set function.
 * 2026-12-06     HRPM         support dual-LPTimer HRPM timebase and weak HAL tick hook
 */

#include <rthw.h>
#include <rtthread.h>

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
#endif

#ifndef RT_USING_HRPM
static rt_tick_t rt_tick = 0;
#endif

/**
 * Optional weak hook invoked on each SysTick interrupt (e.g., for vendor HAL/DDL tick).
 */
RT_WEAK void rt_hw_tick_increase_hook(void)
{
}

/**
 * @addtogroup Clock
 */

/**@{*/

/**
 * This function will return current tick from operating system startup.
 *
 * When RT_USING_HRPM is enabled, the tick is read directly from the always-on
 * low-power Base LPTimer (RT_TICK_PER_SECOND Hz), avoiding sleep/wakeup tick drift.
 *
 * @return current tick
 */
rt_tick_t rt_tick_get(void)
{
#ifdef RT_USING_HRPM
    return rt_hrpm_get_tick();
#else
    /* return the global tick */
    return rt_tick;
#endif
}

/**
 * This function will set current tick.
 * Note: in RT_USING_HRPM mode, the monotonic LPTimer hardware counter is read-only.
 */
void rt_tick_set(rt_tick_t tick)
{
#ifdef RT_USING_HRPM
    (void)tick;
#else
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    rt_tick = tick;
    rt_hw_interrupt_enable(level);
#endif
}

/**
 * This function will notify kernel there is one tick passed. Normally,
 * this function is invoked by clock ISR (SysTick).
 */
void rt_tick_increase(void)
{
    struct rt_thread *thread;

    rt_hw_tick_increase_hook();

#ifndef RT_USING_HRPM
    /* increase the global tick */
    ++rt_tick;
#endif

    /* check time slice */
    thread = rt_thread_self();
    if (thread != RT_NULL)
    {
        --thread->remaining_tick;
        if (thread->remaining_tick == 0)
        {
            /* change to initialized tick */
            thread->remaining_tick = thread->init_tick;

            /* yield */
            rt_thread_yield();
        }
    }

#ifndef RT_USING_HRPM
    /* check timer (in HRPM mode, timers are event-driven by Wakeup LPTimer ISR) */
    rt_timer_check();
#endif
}

/**
 * This function will calculate the tick from millisecond.
 *
 * @param ms the specified millisecond
 *           - Negative Number wait forever
 *           - Zero not wait
 *           - Max 0x7fffffff
 *
 * @return the calculated tick
 */
rt_tick_t rt_tick_from_millisecond(rt_int32_t ms)
{
    rt_tick_t tick;

    if (ms < 0)
    {
        tick = (rt_tick_t)RT_WAITING_FOREVER;
    }
    else
    {
#ifdef RT_USING_HRPM
        tick = rt_hrpm_ms_to_tick((rt_uint32_t)ms);
#else
        tick = RT_TICK_PER_SECOND * (ms / 1000);
        tick += (RT_TICK_PER_SECOND * (ms % 1000) + 999) / 1000;
#endif
    }

    /* return the calculated tick */
    return tick;
}

/**@}*/
