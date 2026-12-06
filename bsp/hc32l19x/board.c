/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * HC32L19x Reference Board Initialization for RT-Thread Nano HRPM.
 */

#include <rtthread.h>
#include <rthw.h>
#include "hc32l19x.h"
#include "sysctrl.h"
#include "flash.h"
#include "ddl.h"

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
#include "drv_lptimer_hc32.h"
#endif

#if defined(__CC_ARM) || defined(__CLANG_ARM)
extern int Image$RW_IRAM1$ZI$Limit;
#define HC32_HEAP_BEGIN     ((void *)&Image$RW_IRAM1$ZI$Limit)
#elif defined(__ICCARM__)
#pragma section="CSTACK"
#define HC32_HEAP_BEGIN     (__segment_end("CSTACK"))
#else
extern int __bss_end__;
#define HC32_HEAP_BEGIN     ((void *)&__bss_end__)
#endif

#ifndef HC32_RAM_END
#define HC32_RAM_END        (0x20000000UL + (32UL * 1024UL))
#endif

static void _hc32_clock_init(void)
{
    /* Switch to 24 MHz RCH */
    Sysctrl_SetRCLTrim(SysctrlRclFreq38400);
    Sysctrl_SetRCLStableTime(SysctrlRclStableCycle64);
    Sysctrl_ClkSourceEnable(SysctrlClkRCL, TRUE);
    Sysctrl_SysClkSwitch(SysctrlClkRCL);

    Sysctrl_SetRCHTrim(SysctrlRchFreq24MHz);
    Sysctrl_ClkSourceEnable(SysctrlClkRCH, TRUE);
    Sysctrl_SysClkSwitch(SysctrlClkRCH);

    Flash_WaitCycle(FlashWaitCycle0);
    Sysctrl_ClkSourceEnable(SysctrlClkRCL, FALSE);
    SystemCoreClockUpdate();

    /* Enable 32.768 kHz external XTL (PC14/PC15) for Dual-LPTimer HRPM */
    M0P_GPIO->PCDIR |= 0xC000U;
    M0P_GPIO->PCADS |= 0xC000U;
    M0P_GPIO->PCPU  &= ~0xC000U;
    M0P_GPIO->PCPD  &= ~0xC000U;
    Sysctrl_XTLDriverCfg(SysctrlXtlAmp1, SysctrlXtalDriver1);
    Sysctrl_SetXTLStableTime(SysctrlXtlStableCycle16384);
    Sysctrl_ClkSourceEnable(SysctrlClkXTL, TRUE);
}

void rt_hw_board_init(void)
{
#if defined(RT_USING_HEAP)
    rt_system_heap_init(HC32_HEAP_BEGIN, (void *)HC32_RAM_END);
#endif

    __set_PRIMASK(0);
    _hc32_clock_init();
    __set_PRIMASK(1);

#ifdef RT_USING_HRPM
    rt_hrpm_lptimer_init(hc32_hrpm_lptimer_ops());
#endif

    /* Configure SysTick at 1 ms for active-mode time-slicing & HC32 DDL tick */
    SysTick_Config(Sysctrl_GetPClkFreq() / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 0);

#ifdef RT_USING_COMPONENTS_INIT
    rt_components_board_init();
#endif
}

/**
 * Cleanly bridge HC32 DDL tick via kernel weak hook (no DDL coupling inside src/clock.c).
 */
void rt_hw_tick_increase_hook(void)
{
    ddl_tick_increase();
}

void SysTick_Handler(void)
{
    rt_interrupt_enter();
    rt_tick_increase();
    rt_interrupt_leave();
}
