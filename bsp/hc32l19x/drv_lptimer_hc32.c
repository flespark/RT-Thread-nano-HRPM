/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * HC32L19x Reference Dual-LPTimer Port for HRPM.
 *
 * Uses M0P_LPTIMER0 (Mode 2 auto-reload, 1Hz overflow) as Base LPTimer and
 * M0P_LPTIMER1 (Mode 1 one-shot) as Wakeup LPTimer, both clocked by 32.768 kHz XTL.
 */

#include <rtthread.h>
#include <rthw.h>
#include "drv_lptimer_hc32.h"
#include "lptim.h"
#include "sysctrl.h"

#ifdef RT_USING_HRPM

static rt_uint32_t _hc32_ticks_per_sec = HRPM_LPTIMER_TICKS_PER_SECOND;

static void _hc32_lptim_init(rt_uint32_t ticks_per_sec)
{
    stc_lptim_cfg_t stcLptCfg;

    _hc32_ticks_per_sec = ticks_per_sec;

    /* 1. Base LPTimer (1Hz free-running auto-reload, Mode 2) */
    rt_memset(&stcLptCfg, 0, sizeof(stcLptCfg));
    Sysctrl_SetPeripheralGate(HC32_BASE_LPTIMER_CLOCK, TRUE);

    stcLptCfg.enPrs    = HC32_LPTIMER_PRESCALER;
    stcLptCfg.enGate   = LptimGateLow;
    stcLptCfg.enGatep  = LptimGatePLow;
    stcLptCfg.enTcksel = LptimXtl;
    stcLptCfg.enTogen  = LptimTogEnLow;
    stcLptCfg.enCt     = LptimTimerFun;
    stcLptCfg.enMd     = LptimMode2; /* auto-reload from ARR to 0xFFFF */
    stcLptCfg.u16Arr   = (uint16_t)(HC32_LPTIMER_OVERFLOW_TICKS - ticks_per_sec);
    Lptim_Init(HC32_BASE_LPTIMER_SEL, &stcLptCfg);

    Lptim_ConfIt(HC32_BASE_LPTIMER_SEL, TRUE);
    EnableNvic(HC32_LPTIMER_IRQn, HC32_LPTIMER_IRQ_LEVEL, TRUE);

    Lptim_Cmd(HC32_BASE_LPTIMER_SEL, TRUE);
    /* Wait for ARR -> CNT synchronization */
    while (HC32_BASE_LPTIMER_SEL->CR_f.WT_FLAG == 0)
    {
    }

    /* 2. Wakeup LPTimer (one-shot, Mode 1, initially stopped) */
    rt_memset(&stcLptCfg, 0, sizeof(stcLptCfg));
    Sysctrl_SetPeripheralGate(HC32_WAKEUP_LPTIMER_CLOCK, TRUE);

    stcLptCfg.enPrs    = HC32_LPTIMER_PRESCALER;
    stcLptCfg.enGate   = LptimGateLow;
    stcLptCfg.enGatep  = LptimGatePLow;
    stcLptCfg.enTcksel = LptimXtl;
    stcLptCfg.enTogen  = LptimTogEnLow;
    stcLptCfg.enCt     = LptimTimerFun;
    stcLptCfg.enMd     = LptimMode1; /* one-shot from ARR to 0xFFFF, stops after IRQ */
    stcLptCfg.u16Arr   = (uint16_t)(HC32_LPTIMER_OVERFLOW_TICKS - ticks_per_sec);
    Lptim_Init(HC32_WAKEUP_LPTIMER_SEL, &stcLptCfg);

    Lptim_ConfIt(HC32_WAKEUP_LPTIMER_SEL, TRUE);
    EnableNvic(HC32_LPTIMER_IRQn, HC32_LPTIMER_IRQ_LEVEL, TRUE);
}

static rt_uint32_t _hc32_base_get_subsec(void)
{
    rt_uint32_t reload = HC32_LPTIMER_OVERFLOW_TICKS - _hc32_ticks_per_sec;
    rt_uint32_t cnt = HC32_BASE_LPTIMER_SEL->CNT;

    return (cnt >= reload) ? (cnt - reload) : 0U;
}

static rt_bool_t _hc32_base_is_overflow_pending(void)
{
    return (TRUE == Lptim_GetItStatus(HC32_BASE_LPTIMER_SEL)) ? RT_TRUE : RT_FALSE;
}

static void _hc32_wakeup_stop(void)
{
    Lptim_Cmd(HC32_WAKEUP_LPTIMER_SEL, FALSE);
    while (HC32_WAKEUP_LPTIMER_SEL->CR_f.WT_FLAG == 0)
    {
    }
    Lptim_ClrItStatus(HC32_WAKEUP_LPTIMER_SEL);
}

static void _hc32_wakeup_preload(rt_uint32_t delay_ticks)
{
    if (delay_ticks > _hc32_ticks_per_sec)
    {
        delay_ticks = _hc32_ticks_per_sec;
    }

    /*
     * Intentionally delay by 1 LPTimer tick (OVERFLOW_TICKS - 1 - delay_ticks) so that
     * at a second boundary the Base 1Hz ISR finishes updating boot_sec before Wakeup ISR fires.
     */
    HC32_WAKEUP_LPTIMER_SEL->ARR = (uint16_t)(HC32_LPTIMER_OVERFLOW_TICKS - 1UL - delay_ticks);
    while (HC32_WAKEUP_LPTIMER_SEL->CR_f.WT_FLAG == 0)
    {
    }
}

static void _hc32_wakeup_start(void)
{
    Lptim_Cmd(HC32_WAKEUP_LPTIMER_SEL, TRUE);
}

static const struct rt_hrpm_lptimer_ops _hc32_ops =
{
    .init                     = _hc32_lptim_init,
    .base_get_subsec          = _hc32_base_get_subsec,
    .base_is_overflow_pending = _hc32_base_is_overflow_pending,
    .wakeup_stop              = _hc32_wakeup_stop,
    .wakeup_preload           = _hc32_wakeup_preload,
    .wakeup_start             = _hc32_wakeup_start,
    .bkup_access              = RT_NULL,
};

const struct rt_hrpm_lptimer_ops *hc32_hrpm_lptimer_ops(void)
{
    return &_hc32_ops;
}

/**
 * Base LPTimer (1Hz) ISR.
 * Note: LPTIMER0 and LPTIMER1 share LPTIM_0_1_IRQn on HC32L19x; HC32's startup
 * dispatcher checks LPTIMER0 before LPTIMER1 so boot_sec updates first.
 */
void LpTim0_IRQHandler(void)
{
    if (TRUE == Lptim_GetItStatus(HC32_BASE_LPTIMER_SEL))
    {
        /* Clear flag FIRST so base_is_overflow_pending() stays accurate */
        Lptim_ClrItStatus(HC32_BASE_LPTIMER_SEL);
        rt_interrupt_enter();
        rt_hrpm_base_timer_isr();
        rt_interrupt_leave();
    }
}

/**
 * Wakeup LPTimer (one-shot) ISR.
 */
void LpTim1_IRQHandler(void)
{
    if (TRUE == Lptim_GetItStatus(HC32_WAKEUP_LPTIMER_SEL))
    {
        /* Clear flag FIRST so near-future timers armed during callbacks are not lost */
        Lptim_ClrItStatus(HC32_WAKEUP_LPTIMER_SEL);
        rt_interrupt_enter();
        rt_hrpm_wakeup_timer_isr();
        rt_interrupt_leave();
    }
}

#endif /* RT_USING_HRPM */
