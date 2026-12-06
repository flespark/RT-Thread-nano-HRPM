/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2021-10-11     zhangsz      first version
 * 2026-12-06     HRPM         HAL decoupled; fixed day_diff, leap-year, is_after,
 *                             validate, get_local_time_sp, next_alarm_time, set_local_time
 */

#include <rtthread.h>
#include <rthw.h>
#include <srtc.h>

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
#endif

#ifdef RT_USING_SRTC

static rt_uint32_t _boot_epoch = 0;
static struct tm _local_time;
static volatile rt_uint32_t _srtc_sec_counter = 0;

void rt_rtc_srtc_init(void)
{
    rt_base_t level;
    const rt_uint32_t init_flag = RTC_INIT_INDICATION;

    if (rt_rtc_bkup_read_initflag() != init_flag || !rt_rtc_tm_validate(&_local_time))
    {
        level = rt_hw_interrupt_disable();
        rt_memset(&_local_time, 0, sizeof(_local_time));
        _local_time.tm_sec  = RT_RTC_DEFAULT_SECOND;
        _local_time.tm_min  = RT_RTC_DEFAULT_MINUTE;
        _local_time.tm_hour = RT_RTC_DEFAULT_HOUR;
        _local_time.tm_mday = RT_RTC_DEFAULT_DAY;
        _local_time.tm_mon  = RT_RTC_DEFAULT_MONTH;
        _local_time.tm_year = RT_RTC_DEFAULT_YEAR;
        _local_time.tm_wday = RT_RTC_DEFAULT_WEEKDAY;
        _srtc_sec_counter   = 0;
        _boot_epoch         = epoch_seconds(&_local_time);
        rt_hw_interrupt_enable(level);

        rt_rtc_bkup_write_initflag(init_flag);
    }
    else
    {
        /* Keep _boot_epoch aligned with retained _local_time when boot_sec restarts at 0 */
        level = rt_hw_interrupt_disable();
        _srtc_sec_counter = 0;
        _boot_epoch       = epoch_seconds(&_local_time);
        rt_hw_interrupt_enable(level);
    }
}

void rt_rtc_srtc_sec_tick(void)
{
    _srtc_sec_counter++;
    rt_rtc_tm_second_add(&_local_time, 1U);
}

void rt_rtc_tm_day_add(struct tm *full_time, int days)
{
    int current_year;
    int current_month;
    int current_day;

    if (full_time == RT_NULL || days <= 0)
    {
        return;
    }

    full_time->tm_wday = (full_time->tm_wday + days) % 7;

    current_year  = full_time->tm_year;
    current_month = full_time->tm_mon;
    current_day   = full_time->tm_mday;

    while (days > 0)
    {
        int month_days_count = days_on_month(current_year, current_month);
        if (days > month_days_count - current_day)
        {
            days -= (month_days_count - current_day + 1);
            current_day = 1;
            if (current_month == 11)
            {
                current_year++;
                current_month = 0;
            }
            else
            {
                current_month++;
            }
        }
        else
        {
            current_day += days;
            days = 0;
        }
    }

    full_time->tm_year = current_year;
    full_time->tm_mon  = current_month;
    full_time->tm_mday = current_day;
}

rt_uint32_t rt_rtc_tm_day_diff(const struct tm *after, const struct tm *prev)
{
    rt_uint32_t prev_elapse_days;
    rt_uint32_t after_elapse_days;
    int year;

    if (after == RT_NULL || prev == RT_NULL)
    {
        return 0;
    }

    prev_elapse_days  = (rt_uint32_t)(days_before_month(prev->tm_year, prev->tm_mon) + prev->tm_mday);
    after_elapse_days = (rt_uint32_t)(days_before_month(after->tm_year, after->tm_mon) + after->tm_mday);

    for (year = prev->tm_year; year < after->tm_year; year++)
    {
        after_elapse_days += IS_LEAP_YEAR(year + 1900) ? 366U : 365U;
    }

    return after_elapse_days - prev_elapse_days;
}

void rt_rtc_tm_second_add(struct tm *full_time, rt_uint32_t seconds)
{
    if (full_time == RT_NULL || seconds == 0U)
    {
        return;
    }

    if (seconds == 1U)
    {
        if (full_time->tm_sec < 59)
        {
            full_time->tm_sec++;
            return;
        }
        full_time->tm_sec = 0;
        if (full_time->tm_min < 59)
        {
            full_time->tm_min++;
            return;
        }
        full_time->tm_min = 0;
        if (full_time->tm_hour < 23)
        {
            full_time->tm_hour++;
            return;
        }
        full_time->tm_hour = 0;
        rt_rtc_tm_day_add(full_time, 1);
        return;
    }

    {
        rt_uint32_t total_sec = (rt_uint32_t)full_time->tm_sec + seconds;
        full_time->tm_sec = (int)(total_sec % 60U);
        if (total_sec >= 60U)
        {
            rt_uint32_t total_min = (rt_uint32_t)full_time->tm_min + (total_sec / 60U);
            full_time->tm_min = (int)(total_min % 60U);
            if (total_min >= 60U)
            {
                rt_uint32_t total_hour = (rt_uint32_t)full_time->tm_hour + (total_min / 60U);
                full_time->tm_hour = (int)(total_hour % 24U);
                if (total_hour >= 24U)
                {
                    rt_rtc_tm_day_add(full_time, (int)(total_hour / 24U));
                }
            }
        }
    }
}

rt_uint32_t rt_rtc_tm_second_diff(const struct tm *after, const struct tm *prev)
{
    rt_uint32_t day_diff = rt_rtc_tm_day_diff(after, prev);
    rt_int32_t sec_part = (after->tm_hour - prev->tm_hour) * 3600
                        + (after->tm_min - prev->tm_min) * 60
                        + (after->tm_sec - prev->tm_sec);
    return (rt_uint32_t)((rt_int64_t)day_diff * 86400LL + (rt_int64_t)sec_part);
}

rt_bool_t rt_rtc_tm_is_after(const struct tm *pre_expect, const struct tm *after_expect)
{
    if (pre_expect == RT_NULL || after_expect == RT_NULL)
    {
        return RT_FALSE;
    }
    return (epoch_seconds(after_expect) > epoch_seconds(pre_expect)) ? RT_TRUE : RT_FALSE;
}

rt_bool_t rt_rtc_tm_validate(const struct tm *full_time)
{
    int max_day;

    if (full_time == RT_NULL)
    {
        return RT_FALSE;
    }
    if (full_time->tm_year < 70 || full_time->tm_mon < 0 || full_time->tm_mon > 11)
    {
        return RT_FALSE;
    }
    max_day = days_on_month(full_time->tm_year, full_time->tm_mon);
    if (full_time->tm_mday < 1 || full_time->tm_mday > max_day)
    {
        return RT_FALSE;
    }
    if (full_time->tm_hour < 0 || full_time->tm_hour > 23 ||
        full_time->tm_min < 0  || full_time->tm_min > 59  ||
        full_time->tm_sec < 0  || full_time->tm_sec > 59)
    {
        return RT_FALSE;
    }
    return RT_TRUE;
}

struct tm rt_rtc_get_local_time_raw(void)
{
    struct tm hold;
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    hold = _local_time;
    rt_hw_interrupt_enable(level);
    return hold;
}

struct tm rt_rtc_get_local_time(void)
{
    struct tm hold = rt_rtc_get_local_time_raw();
    hold.tm_year += 1900;
    hold.tm_mon  += 1;
    return hold;
}

int rt_rtc_get_local_time_sp(rt_uint32_t mask)
{
    struct tm hold;
    int bit_idx;

    if (mask == 0U)
    {
        return 0;
    }

    hold = rt_rtc_get_local_time_raw();
    bit_idx = __rt_ffs((int)mask) - 1;

    switch (1U << bit_idx)
    {
    case RT_RTC_ALARM_MASK_SECOND:
        return hold.tm_sec;
    case RT_RTC_ALARM_MASK_MINUTE:
        return hold.tm_min;
    case RT_RTC_ALARM_MASK_HOUR:
        return hold.tm_hour;
    case RT_RTC_ALARM_MASK_DAY:
        return hold.tm_mday;
    case RT_RTC_ALARM_MASK_WEEKDAY:
        return hold.tm_wday;
    case RT_RTC_ALARM_MASK_MONTH:
        return hold.tm_mon;
    case RT_RTC_ALARM_MASK_YEAR:
        return hold.tm_year;
    default:
        return 0;
    }
}

rt_err_t rt_rtc_set_local_time(const struct tm *full_time)
{
    rt_base_t level;
    rt_uint32_t boot_sec;

    if (!rt_rtc_tm_validate(full_time))
    {
        return -RT_EINVAL;
    }

    level = rt_hw_interrupt_disable();
    _local_time = *full_time;
#ifdef RT_USING_HRPM
    boot_sec = rt_hrpm_lptimer_is_ready() ? rt_hrpm_get_boot_sec() : _srtc_sec_counter;
#else
    boot_sec = _srtc_sec_counter;
#endif
    _boot_epoch = epoch_seconds(&_local_time) - boot_sec;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
}

void rt_rtc_set_boot_epoch(rt_uint32_t epoch_sec)
{
    rt_base_t level;
    rt_uint32_t boot_sec;

    level = rt_hw_interrupt_disable();
#ifdef RT_USING_HRPM
    boot_sec = rt_hrpm_lptimer_is_ready() ? rt_hrpm_get_boot_sec() : _srtc_sec_counter;
#else
    boot_sec = _srtc_sec_counter;
#endif
    _boot_epoch = epoch_sec - boot_sec;
    rt_hw_interrupt_enable(level);
}

rt_uint32_t rt_rtc_get_epoch_sec(void)
{
    rt_base_t level;
    rt_uint32_t boot_sec;
    rt_uint32_t epoch;

    level = rt_hw_interrupt_disable();
#ifdef RT_USING_HRPM
    boot_sec = rt_hrpm_lptimer_is_ready() ? rt_hrpm_get_boot_sec() : _srtc_sec_counter;
#else
    boot_sec = _srtc_sec_counter;
#endif
    epoch = _boot_epoch + boot_sec;
    rt_hw_interrupt_enable(level);

    return epoch;
}

rt_uint32_t rt_rtc_get_next_alarm_time(int alarm, rt_uint8_t mask)
{
    struct tm now, next;

    now = rt_rtc_get_local_time_raw();
    next = now;

    if (mask == RT_RTC_ALARM_SECOND_COUNT)
    {
        rt_uint32_t inc = (alarm > 0) ? (rt_uint32_t)alarm : 1U;
        rt_rtc_tm_second_add(&next, inc);
        return epoch_seconds(&next);
    }

    switch (mask)
    {
    case RT_RTC_ALARM_MASK_YEAR:
        next.tm_year = (alarm > now.tm_year) ? alarm : (now.tm_year + 1);
        break;

    case RT_RTC_ALARM_MASK_MONTH:
        if (alarm <= now.tm_mon)
        {
            next.tm_year++;
        }
        next.tm_mon = alarm;
        break;

    case RT_RTC_ALARM_MASK_WEEKDAY:
    {
        int days_after = (alarm + 7 - now.tm_wday) % 7;
        if (days_after == 0)
        {
            days_after = 7;
        }
        rt_rtc_tm_day_add(&next, days_after);
        break;
    }

    case RT_RTC_ALARM_MASK_DAY:
    {
        int dotm;
        if (alarm <= now.tm_mday)
        {
            if (next.tm_mon == 11)
            {
                next.tm_year++;
                next.tm_mon = 0;
            }
            else
            {
                next.tm_mon++;
            }
        }
        dotm = days_on_month(next.tm_year, next.tm_mon);
        next.tm_mday = (alarm > dotm) ? dotm : ((alarm < 1) ? 1 : alarm);
        break;
    }

    case RT_RTC_ALARM_MASK_HOUR:
        if (alarm <= next.tm_hour)
        {
            rt_rtc_tm_day_add(&next, 1);
        }
        next.tm_hour = alarm;
        break;

    case RT_RTC_ALARM_MASK_MINUTE:
        if (alarm <= next.tm_min)
        {
            rt_rtc_tm_second_add(&next, 3600U);
        }
        next.tm_min = alarm;
        break;

    case RT_RTC_ALARM_MASK_SECOND:
        if (alarm <= next.tm_sec)
        {
            rt_rtc_tm_second_add(&next, 60U);
        }
        next.tm_sec = alarm;
        break;

    default:
        break;
    }

    /* Zero out finer-grained fields below the matched alarm granularity */
    switch (mask)
    {
    case RT_RTC_ALARM_MASK_YEAR:
        next.tm_mon = 0;
        /* fall through */
    case RT_RTC_ALARM_MASK_MONTH:
        next.tm_mday = 1;
        /* fall through */
    case RT_RTC_ALARM_MASK_WEEKDAY:
    case RT_RTC_ALARM_MASK_DAY:
        next.tm_hour = 0;
        /* fall through */
    case RT_RTC_ALARM_MASK_HOUR:
        next.tm_min = 0;
        /* fall through */
    case RT_RTC_ALARM_MASK_MINUTE:
        next.tm_sec = 0;
        /* fall through */
    default:
        break;
    }

    return epoch_seconds(&next);
}

static rt_err_t _srtc_bkup_access(rt_uint32_t reg, rt_uint8_t is_read, rt_uint32_t *val)
{
#ifdef RT_USING_HRPM
    return rt_hrpm_bkup_access(reg, is_read, val);
#else
    static rt_uint32_t fallback_regs[RTC_BKP_USED_NUMBER];
    if (reg >= RTC_BKP_USED_NUMBER || val == RT_NULL)
    {
        return -RT_EINVAL;
    }
    if (is_read)
    {
        *val = fallback_regs[reg];
    }
    else
    {
        fallback_regs[reg] = *val;
    }
    return RT_EOK;
#endif
}

rt_err_t rt_rtc_bkup_write_second(rt_uint32_t seconds)
{
    return _srtc_bkup_access(RTC_BKP_SECONDS, 0, &seconds);
}

rt_uint32_t rt_rtc_bkup_read_second(void)
{
    rt_uint32_t seconds = 0;
    _srtc_bkup_access(RTC_BKP_SECONDS, 1, &seconds);
    return seconds;
}

rt_err_t rt_rtc_bkup_write_subsecond(rt_uint32_t subseconds)
{
    return _srtc_bkup_access(RTC_BKP_SUBSECONDS, 0, &subseconds);
}

rt_uint32_t rt_rtc_bkup_read_subsecond(void)
{
    rt_uint32_t subseconds = 0;
    _srtc_bkup_access(RTC_BKP_SUBSECONDS, 1, &subseconds);
    return subseconds;
}

rt_err_t rt_rtc_bkup_write_context(rt_uint32_t ticks)
{
    return _srtc_bkup_access(RTC_BKP_SYSTICKS, 0, &ticks);
}

rt_uint32_t rt_rtc_bkup_read_context(void)
{
    rt_uint32_t ticks = 0;
    _srtc_bkup_access(RTC_BKP_SYSTICKS, 1, &ticks);
    return ticks;
}

rt_err_t rt_rtc_bkup_write_initflag(rt_uint32_t flag)
{
    return _srtc_bkup_access(RTC_BKP_INIT_FLAG, 0, &flag);
}

rt_uint32_t rt_rtc_bkup_read_initflag(void)
{
    rt_uint32_t initflag = 0;
    _srtc_bkup_access(RTC_BKP_INIT_FLAG, 1, &initflag);
    return initflag;
}

#endif /* RT_USING_SRTC */
