/*
 * Copyright (c) 2006-2026, RT-Thread Development Team & HRPM Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * HC32L19x Reference Dual-LPTimer Port Header for HRPM.
 */

#ifndef __DRV_LPTIMER_HC32_H__
#define __DRV_LPTIMER_HC32_H__

#include <hrpm_lptimer.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Override these macros in your board header if using different LPTimer instances/prescaler */
#ifndef HC32_BASE_LPTIMER_SEL
#define HC32_BASE_LPTIMER_SEL       M0P_LPTIMER0
#endif
#ifndef HC32_BASE_LPTIMER_CLOCK
#define HC32_BASE_LPTIMER_CLOCK     SysctrlPeripheralLpTim0
#endif
#ifndef HC32_WAKEUP_LPTIMER_SEL
#define HC32_WAKEUP_LPTIMER_SEL     M0P_LPTIMER1
#endif
#ifndef HC32_WAKEUP_LPTIMER_CLOCK
#define HC32_WAKEUP_LPTIMER_CLOCK   SysctrlPeripheralLpTim1
#endif
#ifndef HC32_LPTIMER_PRESCALER
#define HC32_LPTIMER_PRESCALER      LptimPrsDiv8   /* 32768 Hz / 8 = 4096 Hz */
#endif
#ifndef HC32_LPTIMER_IRQn
#define HC32_LPTIMER_IRQn           LPTIM_0_1_IRQn
#endif
#ifndef HC32_LPTIMER_IRQ_LEVEL
#define HC32_LPTIMER_IRQ_LEVEL      IrqLevel0
#endif

#define HC32_LPTIMER_OVERFLOW_TICKS (0xFFFFUL + 1UL)

const struct rt_hrpm_lptimer_ops *hc32_hrpm_lptimer_ops(void);

#ifdef __cplusplus
}
#endif

#endif /* __DRV_LPTIMER_HC32_H__ */
