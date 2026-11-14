#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H
/* FreeRTOSConfig.h - kernel configuration for BPEOS (OS-03). Non-default choices:
 *  - 1 kHz tick: 1 ms delay resolution; audio timing comes from the DMA, not the tick.
 *  - 6 priorities: Audio 5 > MIDI 4 > Control 3 > UI/timer 2 > Storage/Logger 1 > Idle 0.
 *  - heap_4, 48 KB: all objects are created once at boot; min-ever-free is logged.
 *  - stack check method 2 + malloc-failed hook + configASSERT (TST-02).
 *  - run-time stats from DWT CYCCNT (TST-03); syscall ceiling 5 (OS-04, see board.h priorities). */
#include <stdint.h>
#define configUSE_PREEMPTION 1
#define configCPU_CLOCK_HZ 168000000u           /* bsp_clock_init(); SysTick runs from the core clock */
#define configTICK_RATE_HZ 1000
#define configMAX_PRIORITIES 6
#define configMINIMAL_STACK_SIZE 128
#define configTOTAL_HEAP_SIZE (48 * 1024)
#define configMAX_TASK_NAME_LEN 12
#define configUSE_TASK_NOTIFICATIONS_ARRAY_ENTRIES 1
#define configUSE_16_BIT_TICKS 0
#define configUSE_MUTEXES 1
#define configUSE_TASK_NOTIFICATIONS 1
#define configQUEUE_REGISTRY_SIZE 8
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0
#define configCHECK_FOR_STACK_OVERFLOW 2
#define configUSE_MALLOC_FAILED_HOOK 1
#define configSUPPORT_DYNAMIC_ALLOCATION 1
#define configSUPPORT_STATIC_ALLOCATION 0
#define configGENERATE_RUN_TIME_STATS 1        /* requirement: log task statistics over UART */
#define configUSE_TRACE_FACILITY 1
#define configUSE_STATS_FORMATTING_FUNCTIONS 1
void rt_stats_timer_init(void);
uint32_t rt_stats_counter(void);
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() rt_stats_timer_init()
#define portGET_RUN_TIME_COUNTER_VALUE() rt_stats_counter()
#define configUSE_TIMERS 1
#define configTIMER_TASK_PRIORITY 2
#define configTIMER_QUEUE_LENGTH 8
#define configTIMER_TASK_STACK_DEPTH 256
#define configPRIO_BITS 4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5   /* ISRs calling FromISR APIs must have prio >= 5 (numerically) */
#define configKERNEL_INTERRUPT_PRIORITY (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
/* Trap with interrupts masked so a debugger shows file/line in the call frame. Also enables the
 * port's vPortValidateInterruptPriority() check: a FromISR call from an ISR with a numerically
 * lower (more urgent) priority than 5 trips this assert. */
void bpeos_assert_failed(const char *file, int line);
#define configASSERT(x) do { if (!(x)) bpeos_assert_failed(__FILE__, __LINE__); } while (0)
#define INCLUDE_vTaskDelay 1
#define INCLUDE_vTaskDelayUntil 1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_vTaskSuspend 1
#define INCLUDE_xTaskGetIdleTaskHandle 1
/* Map FreeRTOS port handlers onto the vector names in startup/startup_stm32f446.c, so the
 * port.c definitions replace the weak Default_Handler aliases. No bare-metal SysTick is used:
 * the kernel owns SysTick (1 kHz) and there is no other SysTick_Handler in the build. */
#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler
#endif
