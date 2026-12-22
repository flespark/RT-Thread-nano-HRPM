#include "test_harness.h"
#include <rthw.h>

struct mock_lptimer_hw g_mock_hw;
static rt_base_t _mock_irq_level = 0;
static rt_uint16_t _mock_crit_level = 0;
static int _mock_exit_critical_count = 0;
static rt_base_t _mock_irq_at_exit_critical = -1;

/* Minimal kernel stubs required for standalone host testing of timer/hrpm/pm/srtc */
rt_base_t rt_hw_interrupt_disable(void)
{
    rt_base_t prev = _mock_irq_level;
    _mock_irq_level = 1;
    return prev;
}

void rt_hw_interrupt_enable(rt_base_t level)
{
    _mock_irq_level = level;
}

rt_uint8_t rt_interrupt_get_nest(void)
{
    return 0;
}

rt_thread_t rt_thread_self(void)
{
    return RT_NULL;
}

rt_err_t rt_thread_yield(void)
{
    return RT_EOK;
}

void rt_enter_critical(void)
{
    _mock_crit_level++;
}

void rt_exit_critical(void)
{
    _mock_irq_at_exit_critical = _mock_irq_level;
    _mock_exit_critical_count++;
    if (_mock_crit_level > 0)
    {
        _mock_crit_level--;
    }
}

rt_uint16_t rt_critical_level(void)
{
    return _mock_crit_level;
}

rt_base_t mock_hw_get_irq_level(void)
{
    return _mock_irq_level;
}

int mock_hw_get_exit_critical_count(void)
{
    return _mock_exit_critical_count;
}

rt_base_t mock_hw_get_irq_at_exit_critical(void)
{
    return _mock_irq_at_exit_critical;
}

void rt_hw_console_output(const char *str)
{
    fputs(str, stdout);
}

/* ---------- Mock Dual-LPTimer Hardware Implementation ---------- */

static void _mock_init(rt_uint32_t ticks_per_sec)
{
    g_mock_hw.ticks_per_sec = ticks_per_sec;
    g_mock_hw.base_subsec = 0;
    g_mock_hw.base_ovf_pending = RT_FALSE;
    g_mock_hw.wakeup_running = RT_FALSE;
    g_mock_hw.wakeup_preload_ticks = 0;
    g_mock_hw.wakeup_remaining_ticks = 0;
    g_mock_hw.wakeup_start_count = 0;
    g_mock_hw.wakeup_stop_count = 0;
    g_mock_hw.wakeup_fire_count = 0;
}

static rt_uint32_t _mock_base_get_subsec(void)
{
    return g_mock_hw.base_subsec;
}

static rt_bool_t _mock_base_is_overflow_pending(void)
{
    return g_mock_hw.base_ovf_pending;
}

static void _mock_wakeup_stop(void)
{
    g_mock_hw.wakeup_running = RT_FALSE;
    g_mock_hw.wakeup_stop_count++;
}

static void _mock_wakeup_preload(rt_uint32_t delay_ticks)
{
    g_mock_hw.wakeup_preload_ticks = delay_ticks;
}

static void _mock_wakeup_start(void)
{
    g_mock_hw.wakeup_running = RT_TRUE;
    /* delay_ticks == 0 fires on next 1 LPTimer tick, matching HC32 (0xFFFF) behavior */
    g_mock_hw.wakeup_remaining_ticks = g_mock_hw.wakeup_preload_ticks + 1U;
    g_mock_hw.wakeup_start_count++;
}

static const struct rt_hrpm_lptimer_ops _mock_ops =
{
    .init                     = _mock_init,
    .base_get_subsec          = _mock_base_get_subsec,
    .base_is_overflow_pending = _mock_base_is_overflow_pending,
    .wakeup_stop              = _mock_wakeup_stop,
    .wakeup_preload           = _mock_wakeup_preload,
    .wakeup_start             = _mock_wakeup_start,
    .bkup_access              = RT_NULL,
};

void mock_hw_reset(void)
{
    _mock_irq_level = 0;
    _mock_crit_level = 0;
    _mock_exit_critical_count = 0;
    _mock_irq_at_exit_critical = -1;
    rt_system_timer_init();
    TEST_ASSERT_EQ(rt_hrpm_lptimer_init(&_mock_ops), RT_EOK);
}

const struct rt_hrpm_lptimer_ops *mock_hw_get_ops(void)
{
    return &_mock_ops;
}

void mock_hw_advance_ticks(rt_uint32_t ticks)
{
    for (rt_uint32_t i = 0; i < ticks; i++)
    {
        g_mock_hw.base_subsec++;
        if (g_mock_hw.base_subsec >= g_mock_hw.ticks_per_sec)
        {
            g_mock_hw.base_subsec = 0;
            g_mock_hw.base_ovf_pending = RT_TRUE;
            /* Clear flag before calling ISR (matches real HAL contract) */
            g_mock_hw.base_ovf_pending = RT_FALSE;
            rt_hrpm_base_timer_isr();
        }

        if (g_mock_hw.wakeup_running)
        {
            if (g_mock_hw.wakeup_remaining_ticks > 0U)
            {
                g_mock_hw.wakeup_remaining_ticks--;
            }
            if (g_mock_hw.wakeup_remaining_ticks == 0U)
            {
                g_mock_hw.wakeup_running = RT_FALSE;
                g_mock_hw.wakeup_fire_count++;
                rt_hrpm_wakeup_timer_isr();
            }
        }
    }
}

void mock_hw_fast_forward_seconds(rt_uint32_t seconds)
{
    for (rt_uint32_t s = 0; s < seconds; s++)
    {
        g_mock_hw.base_subsec = 0;
        rt_hrpm_base_timer_isr();
    }
}
