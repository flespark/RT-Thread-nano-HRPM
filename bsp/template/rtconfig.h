/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Template configuration for RT-Thread Nano HRPM.
 * Copy this file to your project configuration directory and set -DRT_CONFIG_DIR=...
 */

#ifndef RT_CONFIG_H__
#define RT_CONFIG_H__

/* ---------- RT-Thread Kernel ---------- */

#define RT_NAME_MAX                     10
#define RT_ALIGN_SIZE                   8
#define RT_THREAD_PRIORITY_MAX          32

/*
 * In HRPM mode, RT_TICK_PER_SECOND equals the low-power timer tick frequency
 * (e.g., 32768 Hz / 8 = 4096 Hz -> ~0.244 ms resolution, 6.06-day max relative timer).
 * In standard SysTick mode (when RT_USING_HRPM is disabled), typically 1000 Hz.
 */
#define RT_TICK_PER_SECOND              4096

#define RT_USING_OVERFLOW_CHECK
#define IDLE_THREAD_STACK_SIZE          256

#define RT_USING_TIMER_SOFT
#define RT_TIMER_THREAD_PRIO            1
#define RT_TIMER_THREAD_STACK_SIZE      512

/* ---------- HRPM / PM / sRTC ---------- */

#define RT_USING_HRPM
#define HRPM_LPTIMER_TICKS_PER_SECOND   RT_TICK_PER_SECOND

#define RT_USING_PM
#define PM_TICKLESS_THRESHOLD_TIME      2

#define RT_USING_SRTC

/* Uncomment to enable rt_tick_timer_* compatibility alias macros */
/* #define RT_USING_HRPM_LEGACY_API */

/* ---------- Inter-Thread Communication ---------- */

#define RT_USING_SEMAPHORE
#define RT_USING_MUTEX
#define RT_USING_EVENT
#define RT_USING_MAILBOX
/* #define RT_USING_MESSAGEQUEUE */

/* ---------- Memory Management ---------- */

#define RT_USING_HEAP
#define RT_USING_SMALL_MEM

/* ---------- Console & Debug ---------- */

#define RT_USING_CONSOLE
#define RT_CONSOLEBUF_SIZE              256
/* #define RT_CONSOLE_ADD_TIMESTAMP */

/* ---------- Components Init & User Main ---------- */

#define RT_USING_COMPONENTS_INIT
#define RT_USING_USER_MAIN
#define RT_MAIN_THREAD_STACK_SIZE       1024
#define RT_MAIN_THREAD_PRIORITY         10

/* ---------- Optional FinSH / msh ---------- */

/* #define RT_USING_FINSH */
/* #define FINSH_THREAD_NAME               "tshell" */
/* #define FINSH_THREAD_PRIORITY           20 */
/* #define FINSH_THREAD_STACK_SIZE         2048 */
/* #define FINSH_USING_SYMTAB */
/* #define FINSH_CMD_SIZE                  80 */
/* #define MSH_USING_BUILT_IN_COMMANDS */
/* #define FINSH_USING_DESCRIPTION */
/* #define FINSH_ARG_MAX                   10 */

#endif /* RT_CONFIG_H__ */
