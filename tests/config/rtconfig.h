#ifndef RT_CONFIG_H__
#define RT_CONFIG_H__

#define RT_NAME_MAX                     10
#define RT_ALIGN_SIZE                   8
#define RT_THREAD_PRIORITY_MAX          32
#define RT_TICK_PER_SECOND              4096
#define IDLE_THREAD_STACK_SIZE          256

#define RT_USING_HRPM
#define HRPM_LPTIMER_TICKS_PER_SECOND   4096U
#define RT_USING_PM
#define PM_TICKLESS_THRESHOLD_TIME      2
#define RT_USING_SRTC

#define RT_USING_CONSOLE
#define RT_CONSOLEBUF_SIZE              256

#endif /* RT_CONFIG_H__ */
