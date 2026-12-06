/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2021-10-11     zhangsz      first version
 * 2026-12-06     HRPM         decoupled from MCU HAL, fixed leap-year/day-diff/alarm bugs
 */

#ifndef __SRTC_H__
#define __SRTC_H__

#include <stdint.h>
#include <time.h>
#include <rtdef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef RT_RTC_DEFAULT_YEAR
#define RT_RTC_DEFAULT_YEAR     (2025 - 1900)
#endif
#ifndef RT_RTC_DEFAULT_MONTH
#define RT_RTC_DEFAULT_MONTH    (1 - 1)
#endif
#ifndef RT_RTC_DEFAULT_DAY
#define RT_RTC_DEFAULT_DAY      1
#endif
#ifndef RT_RTC_DEFAULT_WEEKDAY
#define RT_RTC_DEFAULT_WEEKDAY  3 /* 2025-01-01 is Wednesday */
#endif
#ifndef RT_RTC_DEFAULT_HOUR
#define RT_RTC_DEFAULT_HOUR     0
#endif
#ifndef RT_RTC_DEFAULT_MINUTE
#define RT_RTC_DEFAULT_MINUTE   0
#endif
#ifndef RT_RTC_DEFAULT_SECOND
#define RT_RTC_DEFAULT_SECOND   0
#endif

/* RTC alarm masks */
#define RT_RTC_ALARM_SECOND_COUNT   0x01 /* relative interval in seconds */
#define RT_RTC_ALARM_MASK_SECOND    0x02 /* specific second every minute */
#define RT_RTC_ALARM_MASK_MINUTE    0x04 /* specific minute every hour */
#define RT_RTC_ALARM_MASK_HOUR      0x08 /* specific hour every day */
#define RT_RTC_ALARM_MASK_DAY       0x10 /* specific day of month */
#define RT_RTC_ALARM_MASK_WEEKDAY   0x20 /* specific day of week (0=Sun..6=Sat) */
#define RT_RTC_ALARM_MASK_MONTH     0x40 /* specific month (0=Jan..11=Dec) */
#define RT_RTC_ALARM_MASK_YEAR      0x80 /* specific year (years since 1900) */
#define RT_RTC_ALARM_MASK_ALL       0xFF
#define RT_RTC_ALARM_MASK_BIT_SIZE  8

/* Days per month in a common year */
#define DAYS_PER_MONTH_ON_COMMON_YEAR           {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}
#define DAYS_ELAPSE_BEFORE_MONTH_ON_COMMON_YEAR {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334}

/* Check if calendar year (e.g. 2024) is a leap year */
#define IS_LEAP_YEAR(year) (((year) % 4 == 0) && (((year) % 100 != 0) || ((year) % 400 == 0)))

/* Number of seconds elapsed between Unix epoch (1970-01-01) and GPS epoch (1980-01-06) + 18 leap seconds */
#define UNIX_GPS_EPOCH_OFFSET   (315964800UL + 18UL)

#ifndef RTC_INIT_INDICATION
#define RTC_INIT_INDICATION     0x12345678UL
#endif

typedef enum rtc_backup_type_e
{
    RTC_BKP_INIT_FLAG = 0,
    RTC_BKP_SECONDS,
    RTC_BKP_SUBSECONDS,
    RTC_BKP_MSBTICKS,
    RTC_BKP_SYSTICKS,
    RTC_BKP_FINAL_FLAG,
    RTC_BKP_USED_NUMBER
} rtc_backup_type_t;

/**
 * Calculate days in a specific year and month.
 * @param year  tm_year (years since 1900)
 * @param month tm_mon (0..11)
 */
rt_inline int days_on_month(int year, int month)
{
    static const int days_per_month[12] = DAYS_PER_MONTH_ON_COMMON_YEAR;

    if (month < 0 || month > 11)
    {
        return 0;
    }
    if (month == 1 && IS_LEAP_YEAR(year + 1900))
    {
        return 29;
    }
    return days_per_month[month];
}

/**
 * Calculate cumulative days before a specific month in a year.
 * @param year  tm_year (years since 1900)
 * @param month tm_mon (0..11)
 */
rt_inline int days_before_month(int year, int month)
{
    static const int days_before[12] = DAYS_ELAPSE_BEFORE_MONTH_ON_COMMON_YEAR;

    if (month < 0 || month > 11)
    {
        return 0;
    }
    return days_before[month] + (((month > 1) && IS_LEAP_YEAR(year + 1900)) ? 1 : 0);
}

/**
 * Calculate Unix epoch seconds from 1970-01-01 00:00:00 UTC.
 * @param tm  POSIX struct tm (tm_year since 1900, tm_mon 0..11, tm_mday 1..31)
 */
rt_inline rt_uint32_t epoch_seconds(const struct tm *tm)
{
    rt_int32_t y = tm->tm_year;
    rt_int32_t days = (y - 70) * 365
                    + ((y - 69) / 4)
                    - ((y - 1) / 100)
                    + ((y + 299) / 400)
                    + days_before_month(y, tm->tm_mon)
                    + (tm->tm_mday - 1);

    return (rt_uint32_t)days * 86400UL
         + (rt_uint32_t)tm->tm_hour * 3600UL
         + (rt_uint32_t)tm->tm_min * 60UL
         + (rt_uint32_t)tm->tm_sec;
}

/* ---------- sRTC Lifecycle (called by HRPM LPTimer) ---------- */

void rt_rtc_srtc_init(void);
void rt_rtc_srtc_sec_tick(void);

/* ---------- Calendar & Epoch APIs ---------- */

void rt_rtc_tm_day_add(struct tm *full_time, int days);
rt_uint32_t rt_rtc_tm_day_diff(const struct tm *after, const struct tm *prev);
void rt_rtc_tm_second_add(struct tm *full_time, rt_uint32_t seconds);
rt_uint32_t rt_rtc_tm_second_diff(const struct tm *after, const struct tm *prev);
rt_bool_t rt_rtc_tm_is_after(const struct tm *pre_expect, const struct tm *after_expect);
rt_bool_t rt_rtc_tm_validate(const struct tm *full_time);

struct tm rt_rtc_get_local_time_raw(void);
struct tm rt_rtc_get_local_time(void);
int rt_rtc_get_local_time_sp(rt_uint32_t mask);
rt_err_t rt_rtc_set_local_time(const struct tm *full_time);

void rt_rtc_set_boot_epoch(rt_uint32_t epoch_sec);
rt_uint32_t rt_rtc_get_epoch_sec(void);
rt_uint32_t rt_rtc_get_next_alarm_time(int alarm, rt_uint8_t mask);

/* ---------- Backup Storage Helpers ---------- */

rt_err_t rt_rtc_bkup_write_second(rt_uint32_t seconds);
rt_uint32_t rt_rtc_bkup_read_second(void);
rt_err_t rt_rtc_bkup_write_subsecond(rt_uint32_t subseconds);
rt_uint32_t rt_rtc_bkup_read_subsecond(void);
rt_err_t rt_rtc_bkup_write_context(rt_uint32_t ticks);
rt_uint32_t rt_rtc_bkup_read_context(void);
rt_err_t rt_rtc_bkup_write_initflag(rt_uint32_t flag);
rt_uint32_t rt_rtc_bkup_read_initflag(void);

#ifdef __cplusplus
}
#endif

#endif /* __SRTC_H__ */
