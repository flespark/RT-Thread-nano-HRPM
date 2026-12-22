#ifndef __TEST_HARNESS_H__
#define __TEST_HARNESS_H__

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <rtthread.h>
#include <hrpm_lptimer.h>

/* Minimal assertion macro for host unit tests */
#define TEST_ASSERT(cond)                                                          \
    do                                                                             \
    {                                                                              \
        if (!(cond))                                                               \
        {                                                                          \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            exit(1);                                                               \
        }                                                                          \
    } while (0)

#define TEST_ASSERT_EQ(a, b)                                                       \
    do                                                                             \
    {                                                                              \
        long long _va = (long long)(a);                                            \
        long long _vb = (long long)(b);                                            \
        if (_va != _vb)                                                            \
        {                                                                          \
            fprintf(stderr, "FAIL: %s:%d: %s (%lld) != %s (%lld)\n",               \
                    __FILE__, __LINE__, #a, _va, #b, _vb);                         \
            exit(1);                                                               \
        }                                                                          \
    } while (0)

/* Simulated Dual-LPTimer hardware model */
struct mock_lptimer_hw
{
    rt_uint32_t ticks_per_sec;
    rt_uint32_t base_subsec;
    rt_bool_t   base_ovf_pending;

    rt_bool_t   wakeup_running;
    rt_uint32_t wakeup_preload_ticks;
    rt_uint32_t wakeup_remaining_ticks;

    int         wakeup_start_count;
    int         wakeup_stop_count;
    int         wakeup_fire_count;
};

extern struct mock_lptimer_hw g_mock_hw;

void mock_hw_reset(void);
const struct rt_hrpm_lptimer_ops *mock_hw_get_ops(void);
rt_base_t mock_hw_get_irq_level(void);
int mock_hw_get_exit_critical_count(void);
rt_base_t mock_hw_get_irq_at_exit_critical(void);

/* Advance simulated LPTimer clock by `ticks` ticks, firing Base/Wakeup ISRs accurately */
void mock_hw_advance_ticks(rt_uint32_t ticks);

/* Fast-forward monotonic seconds without ticking one-by-one (for testing 12.1-day wrap) */
void mock_hw_fast_forward_seconds(rt_uint32_t seconds);

#endif /* __TEST_HARNESS_H__ */
