#include "test_harness.h"
#include <srtc.h>

static void test_leap_year_and_day_diff(void)
{
    TEST_ASSERT_EQ(days_on_month(2024 - 1900, 1), 29); /* 2024 leap */
    TEST_ASSERT_EQ(days_on_month(2025 - 1900, 1), 28); /* 2025 common */
    TEST_ASSERT_EQ(days_on_month(2000 - 1900, 1), 29); /* 2000 leap */
    TEST_ASSERT_EQ(days_on_month(2100 - 1900, 1), 28); /* 2100 common */

    /* Verify day diff across leap year 2000 (was broken when IS_LEAP_YEAR(year) missed +1900) */
    struct tm d1 = { .tm_year = 2000 - 1900, .tm_mon = 0, .tm_mday = 1 };
    struct tm d2 = { .tm_year = 2001 - 1900, .tm_mon = 0, .tm_mday = 1 };
    TEST_ASSERT_EQ(rt_rtc_tm_day_diff(&d2, &d1), 366);

    /* Verify different mday works (was broken by prev->tm_mday typo) */
    struct tm d3 = { .tm_year = 2025 - 1900, .tm_mon = 0, .tm_mday = 10 };
    struct tm d4 = { .tm_year = 2025 - 1900, .tm_mon = 0, .tm_mday = 25 };
    TEST_ASSERT_EQ(rt_rtc_tm_day_diff(&d4, &d3), 15);
}

static void test_is_after_and_validate(void)
{
    /* Cross-year boundary (was broken by component-wise comparison) */
    struct tm dec31 = { .tm_year = 2024 - 1900, .tm_mon = 11, .tm_mday = 31, .tm_hour = 23, .tm_min = 59, .tm_sec = 59 };
    struct tm jan01 = { .tm_year = 2025 - 1900, .tm_mon = 0,  .tm_mday = 1,  .tm_hour = 0,  .tm_min = 0,  .tm_sec = 0 };
    TEST_ASSERT(rt_rtc_tm_is_after(&dec31, &jan01) == RT_TRUE);
    TEST_ASSERT(rt_rtc_tm_is_after(&jan01, &dec31) == RT_FALSE);

    /* Validation */
    TEST_ASSERT(rt_rtc_tm_validate(&dec31) == RT_TRUE); /* hour=23 must be valid */
    struct tm bad_hour = dec31;
    bad_hour.tm_hour = 24;
    TEST_ASSERT(rt_rtc_tm_validate(&bad_hour) == RT_FALSE);

    struct tm feb29_2024 = { .tm_year = 2024 - 1900, .tm_mon = 1, .tm_mday = 29 };
    struct tm feb29_2025 = { .tm_year = 2025 - 1900, .tm_mon = 1, .tm_mday = 29 };
    TEST_ASSERT(rt_rtc_tm_validate(&feb29_2024) == RT_TRUE);
    TEST_ASSERT(rt_rtc_tm_validate(&feb29_2025) == RT_FALSE);
}

static void test_local_time_and_alarms(void)
{
    mock_hw_reset();

    /* Set 2025-02-28 23:45:50 (Friday, wday=5) */
    struct tm now = {
        .tm_year = 2025 - 1900,
        .tm_mon  = 1, /* Feb */
        .tm_mday = 28,
        .tm_wday = 5,
        .tm_hour = 23,
        .tm_min  = 45,
        .tm_sec  = 50
    };
    TEST_ASSERT_EQ(rt_rtc_set_local_time(&now), RT_EOK);

    /* Verify rt_rtc_get_local_time_sp bit indexing */
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_SECOND), 50);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_MINUTE), 45);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_HOUR), 23);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_DAY), 28);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_WEEKDAY), 5);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_MONTH), 1);
    TEST_ASSERT_EQ(rt_rtc_get_local_time_sp(RT_RTC_ALARM_MASK_YEAR), 125);

    /* MASK_HOUR: alarm at 06:00 (<= 23) -> must land on 2025-03-01 06:00:00 */
    struct tm exp_hour = { .tm_year = 125, .tm_mon = 2, .tm_mday = 1, .tm_hour = 6, .tm_min = 0, .tm_sec = 0 };
    TEST_ASSERT_EQ(rt_rtc_get_next_alarm_time(6, RT_RTC_ALARM_MASK_HOUR), epoch_seconds(&exp_hour));

    /* MASK_MINUTE: alarm at :15 (<= 45) -> must land on 2025-03-01 00:15:00 */
    struct tm exp_min = { .tm_year = 125, .tm_mon = 2, .tm_mday = 1, .tm_hour = 0, .tm_min = 15, .tm_sec = 0 };
    TEST_ASSERT_EQ(rt_rtc_get_next_alarm_time(15, RT_RTC_ALARM_MASK_MINUTE), epoch_seconds(&exp_min));

    /* MASK_SECOND: alarm at :10 (<= 50) -> must land on 2025-02-28 23:46:10 */
    struct tm exp_sec = { .tm_year = 125, .tm_mon = 1, .tm_mday = 28, .tm_hour = 23, .tm_min = 46, .tm_sec = 10 };
    TEST_ASSERT_EQ(rt_rtc_get_next_alarm_time(10, RT_RTC_ALARM_MASK_SECOND), epoch_seconds(&exp_sec));

    /* MASK_WEEKDAY: alarm on Friday (5 == current wday) -> must advance +7 days to 2025-03-07 00:00:00 */
    struct tm exp_wday = { .tm_year = 125, .tm_mon = 2, .tm_mday = 7, .tm_hour = 0, .tm_min = 0, .tm_sec = 0 };
    TEST_ASSERT_EQ(rt_rtc_get_next_alarm_time(5, RT_RTC_ALARM_MASK_WEEKDAY), epoch_seconds(&exp_wday));

    /* MASK_DAY: alarm on day 31 in next month (March has 31 days) -> 2025-03-31 00:00:00 */
    /* Wait: 31 > 28 (Feb has 28 days), so clamp to current month? No, day 15 (<= 28) wraps to March 15! */
    struct tm exp_day = { .tm_year = 125, .tm_mon = 2, .tm_mday = 15, .tm_hour = 0, .tm_min = 0, .tm_sec = 0 };
    TEST_ASSERT_EQ(rt_rtc_get_next_alarm_time(15, RT_RTC_ALARM_MASK_DAY), epoch_seconds(&exp_day));

    /* Verify backup enum indices do not collide */
    TEST_ASSERT(RTC_BKP_INIT_FLAG != RTC_BKP_SECONDS);
    rt_rtc_bkup_write_initflag(0xA5A55A5AU);
    rt_rtc_bkup_write_second(12345U);
    TEST_ASSERT_EQ(rt_rtc_bkup_read_initflag(), 0xA5A55A5AU);
    TEST_ASSERT_EQ(rt_rtc_bkup_read_second(), 12345U);
}

int main(void)
{
    test_leap_year_and_day_diff();
    test_is_after_and_validate();
    test_local_time_and_alarms();
    printf("PASS: test_srtc\n");
    return 0;
}
