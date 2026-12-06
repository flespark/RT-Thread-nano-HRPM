#include "test_harness.h"
#include <string.h>

static void test_same_second_timeout(void)
{
    mock_hw_reset();
    mock_hw_advance_ticks(100);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), 100);

    /* Schedule 500 ticks ahead (still in second 0) */
    TEST_ASSERT_EQ(rt_hrpm_set_tick_timeout(600), RT_EOK);
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_TRUE);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_preload_ticks, 500);

    mock_hw_advance_ticks(500);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 0); /* intentional +1 tick guard */
    mock_hw_advance_ticks(1);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 1);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), 601);
}

static void test_future_second_relay(void)
{
    mock_hw_reset();
    mock_hw_advance_ticks(100);

    /* Schedule 3 seconds + 250 ticks in the future (target: sec 3, subsec 350) */
    rt_tick_t target = 3U * 4096U + 350U;
    TEST_ASSERT_EQ(rt_hrpm_set_tick_timeout(target), RT_EOK);

    /* Wakeup LPTimer must NOT be started until Base LPTimer reaches second 3 */
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_FALSE);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_preload_ticks, 350);

    /* Advance to sec 2, subsec 4095: still not started */
    mock_hw_advance_ticks(3U * 4096U - 101U);
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_FALSE);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 0);

    /* 1 more tick hits second 3 -> Base ISR relays to Wakeup LPTimer! */
    mock_hw_advance_ticks(1);
    TEST_ASSERT_EQ(rt_hrpm_get_boot_sec(), 3);
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_TRUE);

    /* Advance 351 ticks -> Wakeup LPTimer fires! */
    mock_hw_advance_ticks(351);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 1);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), target + 1U);
}

static void test_pending_overflow_adapt(void)
{
    mock_hw_reset();
    mock_hw_advance_ticks(4096 * 5 + 10);
    TEST_ASSERT_EQ(rt_hrpm_get_boot_sec(), 5);

    /* Simulate Base timer overflow occurring while IRQs are masked */
    g_mock_hw.base_subsec = 2;
    g_mock_hw.base_ovf_pending = RT_TRUE;

    struct rt_hrpm_time t = rt_hrpm_get_boot_time();
    TEST_ASSERT_EQ(t.sec, 6);
    TEST_ASSERT_EQ(t.subsec, 2);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), 6U * 4096U + 2U);

    g_mock_hw.base_ovf_pending = RT_FALSE;
}

static void test_12_day_wrap_around_boundary(void)
{
    mock_hw_reset();

    /*
     * At 4096 ticks/sec, 32-bit tick wraps at 2^32 / 4096 = 1,048,576 seconds (~12.13 days).
     * Move right before the wrap boundary: sec = 1,048,575, subsec = 3000.
     * current_tick = 1048575 * 4096 + 3000 = 0xFFFFFBB8.
     */
    const rt_uint32_t wrap_sec = (rt_uint32_t)(0x100000000ULL / 4096ULL);
    mock_hw_fast_forward_seconds(wrap_sec - 1U);
    mock_hw_advance_ticks(3000U);

    rt_tick_t now = rt_hrpm_get_tick();
    TEST_ASSERT_EQ(now, 0xFFFFFBB8U);

    /* Schedule 2000 ticks ahead -> wraps across 0xFFFFFFFF to 0x00000388 (sec = wrap_sec, subsec = 904) */
    rt_tick_t target = (rt_tick_t)(now + 2000U);
    TEST_ASSERT_EQ(target, 0x00000388U);

    TEST_ASSERT_EQ(rt_hrpm_set_tick_timeout(target), RT_EOK);
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_FALSE);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_preload_ticks, 904U);

    /* Advance remaining 1096 ticks to cross into second wrap_sec */
    mock_hw_advance_ticks(1096U);
    TEST_ASSERT_EQ(rt_hrpm_get_boot_sec(), wrap_sec);
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_TRUE);

    /* Advance 905 ticks -> fires right at wrapped tick + 1 */
    mock_hw_advance_ticks(905U);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 1);
    TEST_ASSERT_EQ(rt_hrpm_get_tick(), target + 1U);
}

static void test_already_expired_previous_second(void)
{
    mock_hw_reset();
    mock_hw_advance_ticks(4096U * 10U + 200U);

    /* Target was in second 9 (already expired in a previous second!) */
    rt_tick_t past_target = 4096U * 9U + 3500U;
    TEST_ASSERT_EQ(rt_hrpm_set_tick_timeout(past_target), RT_EOK);

    /* Must start immediately with delay 0 (not arm a stale future relay!) */
    TEST_ASSERT(g_mock_hw.wakeup_running == RT_TRUE);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_preload_ticks, 0U);

    mock_hw_advance_ticks(1);
    TEST_ASSERT_EQ(g_mock_hw.wakeup_fire_count, 1);
}

static void test_conversions_and_timestamp(void)
{
    mock_hw_reset();
    TEST_ASSERT_EQ(rt_hrpm_ms_to_tick(0), 0);
    TEST_ASSERT_EQ(rt_hrpm_ms_to_tick(1000), 4096);
    TEST_ASSERT_EQ(rt_hrpm_ms_to_tick(500), 2048);
    TEST_ASSERT_EQ(rt_hrpm_ms_to_tick(250), 1024);
    TEST_ASSERT_EQ(rt_hrpm_tick_to_ms(4096), 1000);
    TEST_ASSERT_EQ(rt_hrpm_tick_to_ms(2048), 500);

    mock_hw_advance_ticks(4096U * 12U + 2048U);
    TEST_ASSERT_EQ(rt_hrpm_get_boot_ms(), 12500U);
    TEST_ASSERT(strcmp(rt_hrpm_get_boot_timestamp(), "   12.500 ") == 0);
}

int main(void)
{
    test_same_second_timeout();
    test_future_second_relay();
    test_pending_overflow_adapt();
    test_12_day_wrap_around_boundary();
    test_already_expired_previous_second();
    test_conversions_and_timestamp();
    printf("PASS: test_hrpm_lptimer\n");
    return 0;
}
