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
#include "gpio.h"
#include "uart.h"
#include "ddl.h"

#ifdef RT_USING_HRPM
#include <hrpm_lptimer.h>
#include "drv_lptimer_hc32.h"
#endif

/*
 * Note: HC32L196PC_GCC_RTT.ld places the .stack section right after .bss and
 * sets _estack at the top of .stack. Starting the RT-Thread heap at _estack
 * avoids overlapping the MSP stack.
 */
#if defined(__CC_ARM) || defined(__CLANG_ARM)
extern int Image$RW_IRAM1$ZI$Limit;
#define HC32_HEAP_BEGIN     ((void *)&Image$RW_IRAM1$ZI$Limit)
#elif defined(__ICCARM__)
#pragma section="CSTACK"
#define HC32_HEAP_BEGIN     (__segment_end("CSTACK"))
#else
extern int _estack;
#define HC32_HEAP_BEGIN     ((void *)&_estack)
#endif

#ifndef HC32_RAM_END
#define HC32_RAM_END        (0x20000000UL + (32UL * 1024UL))
#endif

#ifndef HC32_CONSOLE_UART
#define HC32_CONSOLE_UART       M0P_UART1
#define HC32_CONSOLE_UART_CLK   SysctrlPeripheralUart1
#define HC32_CONSOLE_BAUDRATE   115200U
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

#ifdef RT_USING_CONSOLE
static void _hc32_console_uart_init(void)
{
    stc_gpio_cfg_t gpio_cfg;
    stc_uart_cfg_t uart_cfg;

    Sysctrl_SetPeripheralGate(SysctrlPeripheralGpio, TRUE);
    Sysctrl_SetPeripheralGate(HC32_CONSOLE_UART_CLK, TRUE);

    /* PA02 -> UART1_TX (AF1) */
    DDL_ZERO_STRUCT(gpio_cfg);
    gpio_cfg.enDir = GpioDirOut;
    gpio_cfg.enPu  = GpioPuEnable;
    Gpio_Init(GpioPortA, GpioPin2, &gpio_cfg);
    Gpio_SetAfMode(GpioPortA, GpioPin2, GpioAf1);

    DDL_ZERO_STRUCT(uart_cfg);
    uart_cfg.enRunMode        = UartMskMode1;
    uart_cfg.enStopBit        = UartMsk1bit;
    uart_cfg.enMmdorCk        = UartMskDataOrAddr;
    uart_cfg.stcBaud.u32Baud  = HC32_CONSOLE_BAUDRATE;
    uart_cfg.stcBaud.enClkDiv = UartMsk8Or16Div;
    uart_cfg.stcBaud.u32Pclk  = Sysctrl_GetPClkFreq();
    Uart_Init(HC32_CONSOLE_UART, &uart_cfg);
}

void rt_hw_console_output(const char *str)
{
    rt_size_t i;
    rt_size_t len = rt_strlen(str);

    for (i = 0; i < len; i++)
    {
        if (str[i] == '\n')
        {
            Uart_SendDataPoll(HC32_CONSOLE_UART, '\r');
        }
        Uart_SendDataPoll(HC32_CONSOLE_UART, (uint8_t)str[i]);
    }
}

#ifdef RT_CONSOLE_ADD_TIMESTAMP
const char *rt_hw_console_timestamp(void)
{
#ifdef RT_USING_HRPM
    return rt_hrpm_get_boot_timestamp();
#else
    return RT_NULL;
#endif
}
#endif /* RT_CONSOLE_ADD_TIMESTAMP */
#endif /* RT_USING_CONSOLE */

void rt_hw_board_init(void)
{
#if defined(RT_USING_HEAP)
    rt_system_heap_init(HC32_HEAP_BEGIN, (void *)HC32_RAM_END);
#endif

    __set_PRIMASK(0);
    _hc32_clock_init();
    __set_PRIMASK(1);

#ifdef RT_USING_CONSOLE
    _hc32_console_uart_init();
#endif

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
 * Bridge HC32 DDL tick via kernel weak hook (no DDL coupling inside src/clock.c).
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
