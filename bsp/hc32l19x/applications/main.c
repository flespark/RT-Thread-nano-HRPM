/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Minimal HC32L19x HRPM demonstration application.
 *
 * Demonstrates:
 *   1. High-resolution periodic soft timer backed by Dual-LPTimer Relay.
 *   2. Software RTC calendar alarm timer (rt_rtc_timer_*).
 *   3. Automatic DeepSleep entry/wakeup via Nano PM 2.0 while main sleeps.
 */

#include <rtthread.h>

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
#endif

#ifdef RT_USING_SRTC
#include <srtc.h>
#endif

static struct rt_timer _demo_tick_timer;

static void _demo_tick_cb(void *parameter)
{
    (void)parameter;
#ifdef RT_USING_HRPM
    rt_kprintf("[hrpm] tick timer fired at %u ms (tick=%u)\n",
               rt_hrpm_get_boot_ms(),
               rt_tick_get());
#else
    rt_kprintf("[demo] tick timer fired at tick=%u\n", rt_tick_get());
#endif
}

#ifdef RT_USING_SRTC
static struct rt_timer _demo_rtc_timer;

static void _demo_rtc_cb(void *parameter)
{
    struct tm now = rt_rtc_get_local_time();
    (void)parameter;
    rt_kprintf("[srtc] alarm fired: %04d-%02d-%02d %02d:%02d:%02d (epoch=%u)\n",
               now.tm_year, now.tm_mon, now.tm_mday,
               now.tm_hour, now.tm_min, now.tm_sec,
               rt_rtc_get_epoch_sec());
}
#endif /* RT_USING_SRTC */

int main(void)
{
    rt_kprintf("RT-Thread Nano HRPM on HC32L19x started.\n");

    rt_timer_init(&_demo_tick_timer,
                  "hrpm_tmr",
                  _demo_tick_cb,
                  RT_NULL,
                  rt_tick_from_millisecond(5000),
                  RT_TIMER_FLAG_PERIODIC | RT_TIMER_FLAG_SOFT_TIMER);
    rt_timer_start(&_demo_tick_timer);

#ifdef RT_USING_SRTC
    rt_rtc_timer_init(&_demo_rtc_timer,
                      "rtc_alm",
                      _demo_rtc_cb,
                      RT_NULL,
                      RT_RTC_ALARM_SECOND_COUNT,
                      10,
                      RT_TIMER_FLAG_PERIODIC);
    rt_rtc_timer_start(&_demo_rtc_timer);
#endif

    while (1)
    {
        /* Idle thread automatically enters DeepSleep during this delay */
        rt_thread_mdelay(10000);
    }
}
