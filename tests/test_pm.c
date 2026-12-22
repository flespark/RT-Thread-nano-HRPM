#include "test_harness.h"
#include <pm.h>

static rt_uint8_t g_last_sleep_mode = 0xFF;
static int g_sleep_calls = 0;
static rt_uint8_t g_last_run_mode = 0xFF;
static int g_run_calls = 0;
static int g_notify_enter_calls = 0;
static int g_notify_exit_calls = 0;
static int g_sleep_crit_level = -1;
static int g_notify_enter_crit_level = -1;
static int g_notify_exit_crit_level = -1;
static int g_dev1_suspend_crit_level = -1;
static int g_dev1_resume_crit_level = -1;

static void mock_pm_sleep(struct rt_pm *pm, rt_uint8_t mode)
{
    (void)pm;
    g_last_sleep_mode = mode;
    g_sleep_crit_level = (int)rt_critical_level();
    g_sleep_calls++;
}

static void mock_pm_run(struct rt_pm *pm, rt_uint8_t mode)
{
    (void)pm;
    g_last_run_mode = mode;
    g_run_calls++;
}

static const struct rt_pm_ops g_mock_pm_ops =
{
    .sleep = mock_pm_sleep,
    .run   = mock_pm_run,
};

static int g_dev1_suspended = 0;
static int g_dev2_fail_suspend = 0;
static int g_dev1_resumed = 0;
static int g_dev2_resumed = 0;

static int dev1_suspend(rt_uint8_t id, rt_uint8_t mode)
{
    (void)id; (void)mode;
    g_dev1_suspend_crit_level = (int)rt_critical_level();
    g_dev1_suspended++;
    return RT_EOK;
}
static void dev1_resume(rt_uint8_t id, rt_uint8_t mode)
{
    (void)id; (void)mode;
    g_dev1_resume_crit_level = (int)rt_critical_level();
    g_dev1_resumed++;
}
static int dev2_suspend(rt_uint8_t id, rt_uint8_t mode)
{
    (void)id; (void)mode;
    return g_dev2_fail_suspend ? -RT_EBUSY : RT_EOK;
}
static void dev2_resume(rt_uint8_t id, rt_uint8_t mode)
{
    (void)id; (void)mode;
    g_dev2_resumed++;
}

static void dummy_timer_cb(void *param)
{
    (void)param;
}

static void test_mode_arbitration_and_empty_timer_list(void)
{
    mock_hw_reset();
    g_sleep_calls = 0;
    g_last_sleep_mode = 0xFF;
    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);

    /* Empty timer list -> must sleep cleanly in DEEP mode (not crash!) */
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_sleep_calls, 1);
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_DEEP);

    /* Request LIGHT -> must arbitrate to LIGHT */
    rt_pm_request(PM_SLEEP_MODE_LIGHT);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_LIGHT);

    /* Request NONE -> must arbitrate to NONE */
    rt_pm_request(PM_SLEEP_MODE_NONE);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_NONE);

    /* Release NONE -> falls back to LIGHT */
    rt_pm_release(PM_SLEEP_MODE_NONE);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_LIGHT);

    /* Release LIGHT -> falls back to default DEEP */
    rt_pm_release(PM_SLEEP_MODE_LIGHT);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_DEEP);
}

static void test_tickless_threshold_consistent_units(void)
{
    struct rt_timer t;
    mock_hw_reset();
    g_sleep_calls = 0;
    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);

    /*
     * Advance time significantly (so if tick vs ms units were mixed, next_timeout - ms
     * would wrongly appear huge!).
     */
    mock_hw_fast_forward_seconds(100);

    /* Timer 1 ms away (< PM_TICKLESS_THRESHOLD_TIME = 2 ms) -> must stay NONE */
    rt_timer_init(&t, "short", dummy_timer_cb, RT_NULL, rt_tick_from_millisecond(1), RT_TIMER_FLAG_ONE_SHOT);
    rt_timer_start(&t);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_NONE);

    /* Timer 10 ms away (>= 2 ms threshold) -> must enter DEEP */
    rt_tick_t long_ticks = rt_tick_from_millisecond(10);
    rt_timer_control(&t, RT_TIMER_CTRL_SET_TIME, &long_ticks);
    rt_timer_start(&t);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_last_sleep_mode, PM_SLEEP_MODE_DEEP);

    rt_timer_detach(&t);
}

static void test_device_suspend_rollback(void)
{
    struct rt_device_pm d1 = { .id = 1, .ops = { dev1_suspend, dev1_resume, RT_NULL } };
    struct rt_device_pm d2 = { .id = 2, .ops = { dev2_suspend, dev2_resume, RT_NULL } };

    mock_hw_reset();
    g_sleep_calls = 0;
    g_dev1_suspended = g_dev1_resumed = g_dev2_resumed = 0;
    g_dev2_fail_suspend = 1;

    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);
    rt_pm_device_register(&d1);
    rt_pm_device_register(&d2);

    /* d2 refuses suspend -> d1 must be resumed, d2 NOT resumed, sleep NOT entered */
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_dev1_suspended, 1);
    TEST_ASSERT_EQ(g_dev1_resumed, 1);
    TEST_ASSERT_EQ(g_dev2_resumed, 0);
    TEST_ASSERT_EQ(g_sleep_calls, 0);

    /* Allow suspend -> both suspend & resume, sleep entered */
    g_dev2_fail_suspend = 0;
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_dev1_suspended, 2);
    TEST_ASSERT_EQ(g_dev1_resumed, 2);
    TEST_ASSERT_EQ(g_dev2_resumed, 1);
    TEST_ASSERT_EQ(g_sleep_calls, 1);

    rt_pm_device_unregister(&d1);
    rt_pm_device_unregister(&d2);
}

static void test_run_mode_scaling(void)
{
    mock_hw_reset();
    g_run_calls = 0;
    g_last_run_mode = 0xFF;
    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);

    /* Scale down: deferred until rt_system_power_manager() */
    TEST_ASSERT_EQ(rt_pm_run_enter(PM_RUN_MODE_LOW_SPEED), RT_EOK);
    TEST_ASSERT_EQ(g_run_calls, 0);
    rt_system_power_manager();
    TEST_ASSERT_EQ(g_run_calls, 1);
    TEST_ASSERT_EQ(g_last_run_mode, PM_RUN_MODE_LOW_SPEED);

    /* Scale up: immediate */
    TEST_ASSERT_EQ(rt_pm_run_enter(PM_RUN_MODE_HIGH_SPEED), RT_EOK);
    TEST_ASSERT_EQ(g_run_calls, 2);
    TEST_ASSERT_EQ(g_last_run_mode, PM_RUN_MODE_HIGH_SPEED);
}

static void mock_pm_notify(rt_uint8_t event, rt_uint8_t mode, void *data)
{
    (void)mode;
    (void)data;
    if (event == RT_PM_ENTER_SLEEP)
    {
        g_notify_enter_crit_level = (int)rt_critical_level();
        g_notify_enter_calls++;
    }
    else if (event == RT_PM_EXIT_SLEEP)
    {
        g_notify_exit_crit_level = (int)rt_critical_level();
        g_notify_exit_calls++;
    }
}

static void test_scheduler_locked_across_sleep_and_rollback(void)
{
    struct rt_device_pm d1 = { .id = 1, .ops = { dev1_suspend, dev1_resume, RT_NULL } };
    struct rt_device_pm d2 = { .id = 2, .ops = { dev2_suspend, dev2_resume, RT_NULL } };

    /* 1. Normal sleep path: scheduler stays locked through suspend/notify/sleep/resume,
     *    and unlocks only after interrupts are re-enabled. */
    mock_hw_reset();
    g_sleep_calls = 0;
    g_dev1_suspended = g_dev1_resumed = g_dev2_resumed = 0;
    g_notify_enter_calls = g_notify_exit_calls = 0;
    g_sleep_crit_level = g_notify_enter_crit_level = g_notify_exit_crit_level = -1;
    g_dev1_suspend_crit_level = g_dev1_resume_crit_level = -1;
    g_dev2_fail_suspend = 0;

    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);
    rt_pm_notify_set(mock_pm_notify, RT_NULL);
    rt_pm_device_register(&d1);

    rt_system_power_manager();
    TEST_ASSERT_EQ(g_dev1_suspend_crit_level, 1);
    TEST_ASSERT_EQ(g_notify_enter_crit_level, 1);
    TEST_ASSERT_EQ(g_sleep_crit_level, 1);
    TEST_ASSERT_EQ(g_notify_exit_crit_level, 1);
    TEST_ASSERT_EQ(g_dev1_resume_crit_level, 1);
    TEST_ASSERT_EQ(g_notify_enter_calls, 1);
    TEST_ASSERT_EQ(g_notify_exit_calls, 1);
    TEST_ASSERT_EQ(rt_critical_level(), 0);
    TEST_ASSERT_EQ(mock_hw_get_irq_level(), 0);
    TEST_ASSERT_EQ(mock_hw_get_exit_critical_count(), 1);
    TEST_ASSERT_EQ(mock_hw_get_irq_at_exit_critical(), 0);

    /* 2. Suspend-failure rollback path: scheduler stays locked during rollback
     *    and unlocks after interrupts are re-enabled. */
    mock_hw_reset();
    g_sleep_calls = 0;
    g_dev1_suspended = g_dev1_resumed = g_dev2_resumed = 0;
    g_notify_enter_calls = g_notify_exit_calls = 0;
    g_dev1_suspend_crit_level = g_dev1_resume_crit_level = -1;
    g_dev2_fail_suspend = 1;

    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);
    rt_pm_notify_set(mock_pm_notify, RT_NULL);
    rt_pm_device_register(&d1);
    rt_pm_device_register(&d2);

    rt_system_power_manager();
    TEST_ASSERT_EQ(g_dev1_suspend_crit_level, 1);
    TEST_ASSERT_EQ(g_dev1_resume_crit_level, 1);
    TEST_ASSERT_EQ(g_sleep_calls, 0);
    TEST_ASSERT_EQ(g_notify_enter_calls, 0);
    TEST_ASSERT_EQ(g_notify_exit_calls, 0);
    TEST_ASSERT_EQ(rt_critical_level(), 0);
    TEST_ASSERT_EQ(mock_hw_get_irq_level(), 0);
    TEST_ASSERT_EQ(mock_hw_get_exit_critical_count(), 1);
    TEST_ASSERT_EQ(mock_hw_get_irq_at_exit_critical(), 0);

    /* 3. PM_SLEEP_MODE_NONE fast path: no scheduler lock taken. */
    mock_hw_reset();
    g_sleep_calls = 0;
    g_sleep_crit_level = -1;
    rt_system_pm_init(&g_mock_pm_ops, RT_PM_DEFAULT_TIMER_MASK);
    rt_pm_request(PM_SLEEP_MODE_NONE);

    rt_system_power_manager();
    TEST_ASSERT_EQ(g_sleep_calls, 1);
    TEST_ASSERT_EQ(g_sleep_crit_level, 0);
    TEST_ASSERT_EQ(rt_critical_level(), 0);
    TEST_ASSERT_EQ(mock_hw_get_exit_critical_count(), 0);

    rt_pm_notify_set(RT_NULL, RT_NULL);
    rt_pm_device_unregister(&d1);
    rt_pm_device_unregister(&d2);
}

int main(void)
{
    test_mode_arbitration_and_empty_timer_list();
    test_tickless_threshold_consistent_units();
    test_device_suspend_rollback();
    test_run_mode_scaling();
    test_scheduler_locked_across_sleep_and_rollback();
    printf("PASS: test_pm\n");
    return 0;
}
