#include "test_harness.h"
#include <srtc.h>

static int g_order[16];
static int g_order_idx = 0;

static void record_cb(void *param)
{
    int id = *(int *)param;
    g_order[g_order_idx++] = id;
}

static int g_periodic_count = 0;
static void periodic_cb(void *param)
{
    (void)param;
    g_periodic_count++;
}

static int g_rearm_count = 0;
static struct rt_timer g_rearm_timer;
static void rearm_self_cb(void *param)
{
    (void)param;
    g_rearm_count++;
    if (g_rearm_count == 1)
    {
        rt_tick_t t = 200;
        rt_timer_control(&g_rearm_timer, RT_TIMER_CTRL_SET_TIME, &t);
        rt_timer_start(&g_rearm_timer);
    }
}

static void test_wrap_around_ordering(void)
{
    struct rt_timer t1, t2, t3;
    int id1 = 1, id2 = 2, id3 = 3;

    mock_hw_reset();
    g_order_idx = 0;

    /* Move right before 32-bit wrap: current_tick = 0xFFFFFF00 */
    const rt_uint32_t wrap_sec = (rt_uint32_t)(0x100000000ULL / 4096ULL);
    mock_hw_fast_forward_seconds(wrap_sec - 1U);
    mock_hw_advance_ticks(4096U - 256U);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), 0xFFFFFF00U);

    /*
     * t2 expires BEFORE wrap (+100 -> 0xFFFFFF64)
     * t3 expires AFTER wrap  (+400 -> 0x00000090)
     * t1 expires AFTER wrap  (+800 -> 0x00000220)
     * Insert out of order: t1, t3, t2
     */
    rt_timer_init(&t1, "t1", record_cb, &id1, 800, RT_TIMER_FLAG_ONE_SHOT);
    rt_timer_init(&t2, "t2", record_cb, &id2, 100, RT_TIMER_FLAG_ONE_SHOT);
    rt_timer_init(&t3, "t3", record_cb, &id3, 400, RT_TIMER_FLAG_ONE_SHOT);

    rt_timer_start(&t1);
    rt_timer_start(&t3);
    rt_timer_start(&t2);

    TEST_ASSERT_EQ(rt_timer_next_timeout_tick(), 0xFFFFFF64U);

    mock_hw_advance_ticks(900U);

    TEST_ASSERT_EQ(g_order_idx, 3);
    TEST_ASSERT_EQ(g_order[0], 2);
    TEST_ASSERT_EQ(g_order[1], 3);
    TEST_ASSERT_EQ(g_order[2], 1);
    TEST_ASSERT_EQ(rt_timer_next_timeout_tick(), RT_TICK_MAX);

    rt_timer_detach(&t1);
    rt_timer_detach(&t2);
    rt_timer_detach(&t3);
}

static void test_periodic_and_stop(void)
{
    struct rt_timer tp;
    mock_hw_reset();
    g_periodic_count = 0;

    rt_timer_init(&tp, "per", periodic_cb, RT_NULL, 500, RT_TIMER_FLAG_PERIODIC);
    rt_timer_start(&tp);

    mock_hw_advance_ticks(1600);
    TEST_ASSERT_EQ(g_periodic_count, 3);

    TEST_ASSERT_EQ(rt_timer_stop(&tp), RT_EOK);
    TEST_ASSERT_EQ(rt_timer_next_timeout_tick(), RT_TICK_MAX);

    mock_hw_advance_ticks(1500);
    TEST_ASSERT_EQ(g_periodic_count, 3);

    rt_timer_detach(&tp);
}

static void test_self_rearm_in_callback(void)
{
    mock_hw_reset();
    g_rearm_count = 0;

    rt_timer_init(&g_rearm_timer, "rearm", rearm_self_cb, RT_NULL, 100, RT_TIMER_FLAG_ONE_SHOT);
    rt_timer_start(&g_rearm_timer);

    mock_hw_advance_ticks(150);
    TEST_ASSERT_EQ(g_rearm_count, 1);

    mock_hw_advance_ticks(250);
    TEST_ASSERT_EQ(g_rearm_count, 2);
    TEST_ASSERT_EQ(rt_timer_next_timeout_tick(), RT_TICK_MAX);

    rt_timer_detach(&g_rearm_timer);
}

static int g_rtc_fired = 0;
static void rtc_cb(void *param)
{
    (void)param;
    g_rtc_fired++;
}

static void test_rtc_alarm_timer(void)
{
    struct rt_timer rt;
    mock_hw_reset();
    g_rtc_fired = 0;

    /* Fire every 3 seconds via RT_RTC_ALARM_SECOND_COUNT */
    rt_rtc_timer_init(&rt, "rtc3s", rtc_cb, RT_NULL, RT_RTC_ALARM_SECOND_COUNT, 3, RT_TIMER_FLAG_PERIODIC);
    rt_rtc_timer_start(&rt);

    mock_hw_fast_forward_seconds(2);
    TEST_ASSERT_EQ(g_rtc_fired, 0);

    mock_hw_fast_forward_seconds(1);
    TEST_ASSERT_EQ(g_rtc_fired, 1);

    mock_hw_fast_forward_seconds(6);
    TEST_ASSERT_EQ(g_rtc_fired, 3);

    rt_rtc_timer_stop(&rt);
    mock_hw_fast_forward_seconds(10);
    TEST_ASSERT_EQ(g_rtc_fired, 3);

    rt_rtc_timer_detach(&rt);
}

int main(void)
{
    test_wrap_around_ordering();
    test_periodic_and_stop();
    test_self_rearm_in_callback();
    test_rtc_alarm_timer();
    printf("PASS: test_timer_wrap\n");
    return 0;
}
