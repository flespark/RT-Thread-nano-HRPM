/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * HC32L19x Reference PM Operations Port for RT-Thread Nano HRPM.
 */

#include <rtthread.h>
#include <pm.h>
#include "hc32l19x.h"
#include "sysctrl.h"
#include "flash.h"
#include "lpm.h"

#ifdef RT_USING_PM

static void _hc32_system_clock_config(en_sysctrl_rch_freq_t target_freq)
{
    Sysctrl_SetRCLTrim(SysctrlRclFreq38400);
    Sysctrl_SetRCLStableTime(SysctrlRclStableCycle64);
    Sysctrl_ClkSourceEnable(SysctrlClkRCL, TRUE);
    Sysctrl_SysClkSwitch(SysctrlClkRCL);

    Sysctrl_SetRCHTrim(target_freq);
    Sysctrl_ClkSourceEnable(SysctrlClkRCH, TRUE);
    Sysctrl_SysClkSwitch(SysctrlClkRCH);

    Flash_WaitCycle(FlashWaitCycle0);
    Sysctrl_ClkSourceEnable(SysctrlClkRCL, FALSE);

    SystemCoreClockUpdate();
}

static void _hc32_pm_sleep(struct rt_pm *pm, rt_uint8_t mode)
{
    (void)pm;

    switch (mode)
    {
    case PM_SLEEP_MODE_NONE:
        break;

    case PM_SLEEP_MODE_LIGHT:
        /*
         * NOTE: On HC32L19x silicon, executing WFI with PRIMASK=1 (interrupts masked)
         * prevents the MCU from waking up, so IRQs must be enabled immediately before
         * entering Sleep/DeepSleep.
         * Be aware that a narrow lost-wakeup race window exists between __enable_irq()
         * and __WFI() if an IRQ fires and readies a thread before WFI executes. On MCUs
         * whose WIC/WFI supports waking with PRIMASK=1 (or SEVONPEND + WFE), keep IRQs
         * masked across WFI and re-enable them after wakeup instead.
         */
        __enable_irq();
        Lpm_GotoSleep(FALSE);
        __disable_irq();
        break;

    case PM_SLEEP_MODE_DEEP:
        /* See NOTE above regarding HC32L19x PRIMASK=0 wakeup requirement */
        __enable_irq();
        Lpm_GotoDeepSleep(FALSE);
        __disable_irq();
        break;

    default:
        break;
    }
}

static void _hc32_pm_run(struct rt_pm *pm, rt_uint8_t mode)
{
    static rt_uint8_t last_mode = RT_PM_DEFAULT_RUN_MODE;
    (void)pm;

    if (mode == last_mode)
    {
        return;
    }
    last_mode = mode;

    switch (mode)
    {
    case PM_RUN_MODE_HIGH_SPEED:
        _hc32_system_clock_config(SysctrlRchFreq24MHz);
        break;
    case PM_RUN_MODE_LOW_SPEED:
        _hc32_system_clock_config(SysctrlRchFreq4MHz);
        break;
    default:
        break;
    }

    SysTick_Config(Sysctrl_GetPClkFreq() / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 0);
}

int hc32_drv_pm_init(void)
{
    static const struct rt_pm_ops _ops =
    {
        .sleep = _hc32_pm_sleep,
        .run   = _hc32_pm_run,
    };

    rt_system_pm_init(&_ops, RT_PM_DEFAULT_TIMER_MASK);
    return 0;
}
INIT_PREV_EXPORT(hc32_drv_pm_init);

#endif /* RT_USING_PM */
