/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Portable PM operations template for RT-Thread Nano HRPM.
 */

#include <pm.h>

#ifdef RT_USING_PM

static void _port_pm_sleep(struct rt_pm *pm, rt_uint8_t mode)
{
    (void)pm;

    switch (mode)
    {
    case PM_SLEEP_MODE_NONE:
        break;

    case PM_SLEEP_MODE_LIGHT:
        /* TODO: Enter MCU Sleep mode (e.g., __WFI()) */
        break;

    case PM_SLEEP_MODE_DEEP:
        /*
         * TODO: Enter MCU DeepSleep/Stop mode (e.g., STM32 HAL_PWREx_EnterSTOP2Mode,
         * HC32 Lpm_GotoDeepSleep). Ensure clocks/SysTick are restored on wakeup if needed.
         */
        break;

    default:
        break;
    }
}

static void _port_pm_run(struct rt_pm *pm, rt_uint8_t mode)
{
    (void)pm;

    switch (mode)
    {
    case PM_RUN_MODE_HIGH_SPEED:
        /* TODO: Switch MCU system clock to high-speed frequency and update SysTick */
        break;

    case PM_RUN_MODE_LOW_SPEED:
        /* TODO: Switch MCU system clock to low-speed frequency and update SysTick */
        break;

    default:
        break;
    }
}

static const struct rt_pm_ops _template_pm_ops =
{
    .sleep = _port_pm_sleep,
    .run   = _port_pm_run,
};

const struct rt_pm_ops *bsp_get_pm_ops(void)
{
    return &_template_pm_ops;
}

#endif /* RT_USING_PM */
