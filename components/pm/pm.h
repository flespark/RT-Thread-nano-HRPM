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
 * 2026-12-06     HRPM         Nano device-free PM, HAL decoupled, fixed unit & arbitration bugs
 */

#ifndef __PM_H__
#define __PM_H__

#include <rtdef.h>
#include <rtthread.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef PM_USING_CUSTOM_CONFIG
#include <pm_cfg.h>
#else

/* All sleep modes used for rt_pm_request() and rt_pm_release() */
enum
{
    PM_SLEEP_MODE_NONE = 0,
    PM_SLEEP_MODE_LIGHT,
    PM_SLEEP_MODE_DEEP,
    PM_SLEEP_MODE_MAX,
};

/* All run modes used for rt_pm_run_enter() */
enum
{
    PM_RUN_MODE_HIGH_SPEED = 0,
    PM_RUN_MODE_LOW_SPEED,
    PM_RUN_MODE_MAX,
};

#ifndef RT_PM_DEFAULT_SLEEP_MODE
#define RT_PM_DEFAULT_SLEEP_MODE    PM_SLEEP_MODE_DEEP
#endif

#ifndef RT_PM_DEFAULT_RUN_MODE
#define RT_PM_DEFAULT_RUN_MODE      PM_RUN_MODE_HIGH_SPEED
#endif

#ifndef RT_PM_DEFAULT_TIMER_MASK
#define RT_PM_DEFAULT_TIMER_MASK    ((1UL << PM_SLEEP_MODE_LIGHT) | (1UL << PM_SLEEP_MODE_DEEP))
#endif

#ifndef PM_SLEEP_MODE_NAMES
#define PM_SLEEP_MODE_NAMES         { "None Mode", "Light Sleep", "Deep Sleep" }
#endif

#ifndef PM_RUN_MODE_NAMES
#define PM_RUN_MODE_NAMES           { "High Speed", "Low Speed" }
#endif

#endif /* PM_USING_CUSTOM_CONFIG */

enum
{
    RT_PM_FREQUENCY_PENDING = 0x01,
};

enum
{
    RT_PM_ENTER_SLEEP = 0,
    RT_PM_EXIT_SLEEP,
};

struct rt_pm;

/**
 * MCU low-power mode operations.
 *
 * NOTE: sleep() is invoked with interrupts disabled. Board ports are responsible
 * for MCU-specific WFI/PRIMASK handling (for example, Cortex-M0/M0+ deep-sleep
 * entry requirements) and must return with interrupts disabled or rely on pm.c
 * restoring the saved interrupt level.
 */
struct rt_pm_ops
{
    void (*sleep)(struct rt_pm *pm, rt_uint8_t mode);
    void (*run)(struct rt_pm *pm, rt_uint8_t mode);
};

/**
 * Lightweight device PM callbacks (no RT_USING_DEVICE dependency).
 */
struct rt_device_pm_ops
{
    int  (*suspend)(rt_uint8_t id, rt_uint8_t mode);
    void (*resume)(rt_uint8_t id, rt_uint8_t mode);
    int  (*frequency_change)(rt_uint8_t id, rt_uint8_t mode);
};

struct rt_device_pm
{
    rt_uint8_t id;
    struct rt_device_pm_ops ops;
    rt_slist_t list;
};

struct rt_pm_notify
{
    void (*notify)(rt_uint8_t event, rt_uint8_t mode, void *data);
    void *data;
};

/**
 * Power manager state object
 */
struct rt_pm
{
    rt_uint8_t modes[PM_SLEEP_MODE_MAX];
    rt_uint8_t sleep_mode;    /* active sleep mode */
    rt_uint8_t run_mode;      /* active running mode */

    rt_slist_t device_list;   /* registered device PM nodes */

    rt_uint8_t timer_mask;
    rt_uint8_t flags;

    const struct rt_pm_ops *ops;
};

void rt_pm_request(rt_uint8_t sleep_mode);
void rt_pm_release(rt_uint8_t sleep_mode);
void rt_pm_release_all(rt_uint8_t sleep_mode);
void rt_pm_default_set(rt_uint8_t sleep_mode);
rt_uint8_t rt_pm_get_sleep_mode(void);

int  rt_pm_run_enter(rt_uint8_t run_mode);

void rt_pm_device_register(struct rt_device_pm *device_pm);
void rt_pm_device_unregister(struct rt_device_pm *device_pm);

void rt_pm_notify_set(void (*notify)(rt_uint8_t event, rt_uint8_t mode, void *data), void *data);

void rt_system_pm_init(const struct rt_pm_ops *ops, rt_uint8_t timer_mask);
void rt_system_power_manager(void);

#ifdef __cplusplus
}
#endif

#endif /* __PM_H__ */
