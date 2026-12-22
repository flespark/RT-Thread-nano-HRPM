/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2012-06-02     Bernard      the first version
 * 2018-08-02     Tanek        split run and sleep modes, support custom mode
 * 2019-04-28     Zero-Free    improve PM mode and device ops interface
 * 2020-11-23     zhangsz      update pm mode select
 * 2020-11-27     zhangsz      update pm 2.0
 * 2026-12-06     HRPM         HAL decoupled; fixed tick unit mismatch, IRQ level
 *                             restore, sleep mode arbitration, and empty timer list
 */

#include <rtthread.h>
#include <rthw.h>
#include <pm.h>

#ifdef RT_USING_PM

/* Minimum remaining sleep duration (in milliseconds) to enter low-power sleep */
#ifndef PM_TICKLESS_THRESHOLD_TIME
#define PM_TICKLESS_THRESHOLD_TIME          2
#endif

#ifndef PM_TICKLESS_THRESHOLD_MODE
#define PM_TICKLESS_THRESHOLD_MODE          PM_SLEEP_MODE_NONE
#endif

#ifdef PM_ENABLE_THRESHOLD_SLEEP_MODE
#ifndef PM_LIGHT_THRESHOLD_TIME
#define PM_LIGHT_THRESHOLD_TIME             5
#endif
#ifndef PM_DEEP_THRESHOLD_TIME
#define PM_DEEP_THRESHOLD_TIME              20
#endif
#endif

static struct rt_pm _pm;
static struct rt_pm_notify _pm_notify = {RT_NULL, RT_NULL};
static rt_uint8_t _pm_default_sleep = RT_PM_DEFAULT_SLEEP_MODE;
static rt_uint8_t _pm_init_flag = 0;

/**
 * Select the shallowest requested sleep mode (lowest index with non-zero refcount).
 */
static rt_uint8_t _pm_select_sleep_mode(struct rt_pm *pm)
{
    rt_uint8_t mode;

    for (mode = PM_SLEEP_MODE_NONE; mode < PM_SLEEP_MODE_MAX; mode++)
    {
        if (pm->modes[mode] > 0)
        {
            return mode;
        }
    }

    return _pm_default_sleep;
}

static void _pm_sleep(struct rt_pm *pm, rt_uint8_t sleep_mode)
{
    if (pm->ops != RT_NULL && pm->ops->sleep != RT_NULL)
    {
        pm->ops->sleep(pm, sleep_mode);
    }
}

void rt_pm_device_register(struct rt_device_pm *device_pm)
{
    rt_base_t level;

    if (device_pm == RT_NULL)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    rt_slist_init(&device_pm->list);
    rt_slist_append(&_pm.device_list, &device_pm->list);
    rt_hw_interrupt_enable(level);
}

void rt_pm_device_unregister(struct rt_device_pm *device_pm)
{
    rt_base_t level;
    rt_slist_t *node;

    if (device_pm == RT_NULL)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    for (node = rt_slist_first(&_pm.device_list); node != RT_NULL; node = rt_slist_next(node))
    {
        if (rt_slist_entry(node, struct rt_device_pm, list) == device_pm)
        {
            rt_slist_remove(&_pm.device_list, &device_pm->list);
            break;
        }
    }
    rt_hw_interrupt_enable(level);
}

static int _pm_device_suspend(rt_uint8_t mode, struct rt_device_pm **failed_dev)
{
    rt_slist_t *node;
    struct rt_device_pm *dev;
    int ret = RT_EOK;

    if (failed_dev != RT_NULL)
    {
        *failed_dev = RT_NULL;
    }

    for (node = rt_slist_first(&_pm.device_list); node != RT_NULL; node = rt_slist_next(node))
    {
        dev = rt_slist_entry(node, struct rt_device_pm, list);
        if (dev->ops.suspend != RT_NULL)
        {
            ret = dev->ops.suspend(dev->id, mode);
            if (ret != RT_EOK)
            {
                if (failed_dev != RT_NULL)
                {
                    *failed_dev = dev;
                }
                break;
            }
        }
    }

    return ret;
}

static void _pm_device_resume_until(rt_uint8_t mode, struct rt_device_pm *stop_before)
{
    rt_slist_t *node;
    struct rt_device_pm *dev;

    for (node = rt_slist_first(&_pm.device_list); node != RT_NULL; node = rt_slist_next(node))
    {
        dev = rt_slist_entry(node, struct rt_device_pm, list);
        if (dev == stop_before)
        {
            break;
        }
        if (dev->ops.resume != RT_NULL)
        {
            dev->ops.resume(dev->id, mode);
        }
    }
}

static void _pm_device_frequency_change(rt_uint8_t mode)
{
    rt_slist_t *node;
    struct rt_device_pm *dev;

    for (node = rt_slist_first(&_pm.device_list); node != RT_NULL; node = rt_slist_next(node))
    {
        dev = rt_slist_entry(node, struct rt_device_pm, list);
        if (dev->ops.frequency_change != RT_NULL)
        {
            dev->ops.frequency_change(dev->id, mode);
        }
    }
}

static void _pm_frequency_scaling(struct rt_pm *pm)
{
    rt_base_t level;

    if (pm->flags & RT_PM_FREQUENCY_PENDING)
    {
        level = rt_hw_interrupt_disable();
        if (pm->ops != RT_NULL && pm->ops->run != RT_NULL)
        {
            pm->ops->run(pm, pm->run_mode);
        }
        _pm_device_frequency_change(pm->run_mode);
        pm->flags &= (rt_uint8_t)(~RT_PM_FREQUENCY_PENDING);
        rt_hw_interrupt_enable(level);
    }
}

/**
 * Determine effective sleep mode based on remaining ticks until next timer timeout.
 *
 * @param cur_mode     arbitrated target sleep mode
 * @param remain_ticks remaining kernel ticks until next timeout (RT_TICK_MAX / 2 if none)
 */
RT_WEAK rt_uint8_t pm_get_sleep_threshold_mode(rt_uint8_t cur_mode, rt_int32_t remain_ticks)
{
    rt_tick_t min_threshold_ticks;

    if (_pm_init_flag == 0 || cur_mode >= PM_SLEEP_MODE_MAX || cur_mode == PM_SLEEP_MODE_NONE)
    {
        return cur_mode;
    }

    min_threshold_ticks = rt_tick_from_millisecond(PM_TICKLESS_THRESHOLD_TIME);
    if (remain_ticks < (rt_int32_t)min_threshold_ticks)
    {
        return PM_TICKLESS_THRESHOLD_MODE;
    }

#ifdef PM_ENABLE_THRESHOLD_SLEEP_MODE
    if (cur_mode >= PM_SLEEP_MODE_DEEP &&
        remain_ticks < (rt_int32_t)rt_tick_from_millisecond(PM_DEEP_THRESHOLD_TIME))
    {
        if (remain_ticks >= (rt_int32_t)rt_tick_from_millisecond(PM_LIGHT_THRESHOLD_TIME))
        {
            return PM_SLEEP_MODE_LIGHT;
        }
        return PM_SLEEP_MODE_NONE;
    }
#endif

    return cur_mode;
}

static void _pm_change_sleep_mode(struct rt_pm *pm)
{
    rt_base_t level;
    rt_tick_t next_timeout;
    rt_int32_t remain_ticks;
    rt_uint8_t sleep_mode;
    struct rt_device_pm *failed_dev = RT_NULL;

    level = rt_hw_interrupt_disable();

    pm->sleep_mode = _pm_select_sleep_mode(pm);
    sleep_mode = pm->sleep_mode;

    if (sleep_mode == PM_SLEEP_MODE_NONE)
    {
        _pm_sleep(pm, PM_SLEEP_MODE_NONE);
        rt_hw_interrupt_enable(level);
        return;
    }

    next_timeout = rt_timer_next_timeout_tick();
    if (next_timeout == RT_TICK_MAX)
    {
        /* No active tick timer: allow sleeping until an external IRQ or RTC alarm */
        remain_ticks = (rt_int32_t)(RT_TICK_MAX / 2U);
    }
    else
    {
        /* Both next_timeout and rt_tick_get() are in identical kernel tick units */
        remain_ticks = (rt_int32_t)(next_timeout - rt_tick_get());
    }

    sleep_mode = pm_get_sleep_threshold_mode(sleep_mode, remain_ticks);
    if (sleep_mode == PM_SLEEP_MODE_NONE)
    {
        _pm_sleep(pm, PM_SLEEP_MODE_NONE);
        rt_hw_interrupt_enable(level);
        return;
    }

    /*
     * Lock the scheduler across device suspend/sleep/resume: if a board port
     * re-enables IRQs inside sleep() (e.g., HC32L19x WFI requires PRIMASK=0),
     * disabling IRQs alone does not stop a waking ISR's rt_schedule() -> PendSV
     * from switching threads before RT_PM_EXIT_SLEEP and device resume finish.
     */
    rt_enter_critical();

    /* Suspend registered devices; roll back if any device refuses */
    if (_pm_device_suspend(sleep_mode, &failed_dev) != RT_EOK)
    {
        _pm_device_resume_until(sleep_mode, failed_dev);
        rt_hw_interrupt_enable(level);
        rt_exit_critical();
        return;
    }

    if (_pm_notify.notify != RT_NULL)
    {
        _pm_notify.notify(RT_PM_ENTER_SLEEP, sleep_mode, _pm_notify.data);
    }

    _pm_sleep(pm, sleep_mode);

    if (_pm_notify.notify != RT_NULL)
    {
        _pm_notify.notify(RT_PM_EXIT_SLEEP, sleep_mode, _pm_notify.data);
    }

    _pm_device_resume_until(sleep_mode, RT_NULL);

    rt_hw_interrupt_enable(level);
    rt_exit_critical();
}

void rt_system_power_manager(void)
{
    if (_pm_init_flag == 0)
    {
        return;
    }

    _pm_frequency_scaling(&_pm);
    _pm_change_sleep_mode(&_pm);
}

void rt_pm_request(rt_uint8_t mode)
{
    rt_base_t level;

    if (_pm_init_flag == 0 || mode >= PM_SLEEP_MODE_MAX)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    if (_pm.modes[mode] < 255)
    {
        _pm.modes[mode]++;
    }
    rt_hw_interrupt_enable(level);
}

void rt_pm_release(rt_uint8_t mode)
{
    rt_base_t level;

    if (_pm_init_flag == 0 || mode >= PM_SLEEP_MODE_MAX)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    if (_pm.modes[mode] > 0)
    {
        _pm.modes[mode]--;
    }
    rt_hw_interrupt_enable(level);
}

void rt_pm_release_all(rt_uint8_t mode)
{
    rt_base_t level;

    if (_pm_init_flag == 0 || mode >= PM_SLEEP_MODE_MAX)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    _pm.modes[mode] = 0;
    rt_hw_interrupt_enable(level);
}

void rt_pm_default_set(rt_uint8_t sleep_mode)
{
    rt_base_t level;

    if (sleep_mode >= PM_SLEEP_MODE_MAX)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    _pm_default_sleep = sleep_mode;
    rt_hw_interrupt_enable(level);
}

rt_uint8_t rt_pm_get_sleep_mode(void)
{
    return _pm.sleep_mode;
}

int rt_pm_run_enter(rt_uint8_t mode)
{
    rt_base_t level;

    if (_pm_init_flag == 0)
    {
        return -RT_EIO;
    }

    if (mode >= PM_RUN_MODE_MAX)
    {
        return -RT_EINVAL;
    }

    level = rt_hw_interrupt_disable();
    if (mode < _pm.run_mode)
    {
        /* Scaling up frequency takes effect immediately */
        if (_pm.ops != RT_NULL && _pm.ops->run != RT_NULL)
        {
            _pm.ops->run(&_pm, mode);
        }
        _pm_device_frequency_change(mode);
    }
    else if (mode > _pm.run_mode)
    {
        /* Scaling down frequency is deferred until idle */
        _pm.flags |= RT_PM_FREQUENCY_PENDING;
    }
    _pm.run_mode = mode;
    rt_hw_interrupt_enable(level);

    return RT_EOK;
}

void rt_pm_notify_set(void (*notify)(rt_uint8_t event, rt_uint8_t mode, void *data), void *data)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    _pm_notify.notify = notify;
    _pm_notify.data = data;
    rt_hw_interrupt_enable(level);
}

void rt_system_pm_init(const struct rt_pm_ops *ops, rt_uint8_t timer_mask)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    rt_memset(&_pm, 0, sizeof(_pm));
    _pm.sleep_mode = _pm_default_sleep;
    _pm.run_mode   = RT_PM_DEFAULT_RUN_MODE;
    _pm.timer_mask = timer_mask;
    _pm.ops        = ops;
    rt_slist_init(&_pm.device_list);
    _pm_init_flag  = 1;
    rt_hw_interrupt_enable(level);
}

#endif /* RT_USING_PM */
