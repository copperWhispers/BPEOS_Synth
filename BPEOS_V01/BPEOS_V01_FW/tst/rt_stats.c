/* rt_stats.c - run-time statistics clock for vTaskGetRunTimeStats (OS-03, TST-03).
 * DWT CYCCNT counts CPU cycles but is only 32 bits: it wraps every 25.6 s at 168 MHz, which made
 * the stats go wrong after the first wrap (IDLE 1733 %). This extends it in software: every read
 * (at least once per context switch, so far more often than every 25 s) notices a wrap and bumps
 * the high bits. Result: CYCCNT / 256 = 656 kHz as a true 32-bit count, wrapping after ~1.8 h. */
#include <stdint.h>
#include "board.h"

static uint32_t last, high;

void rt_stats_timer_init(void) {
  DEMCR |= 1u << 24;          /* TRCENA */
  DWT_CYCCNT = 0;
  DWT_CTRL |= 1u;             /* CYCCNTENA */
  last = 0; high = 0;
}

uint32_t rt_stats_counter(void) {
  uint32_t primask;
  __asm volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");   /* called from tasks too */
  uint32_t now = DWT_CYCCNT;
  if (now < last) high++;
  last = now;
  uint32_t v = (high << 24) | (now >> 8);
  __asm volatile("msr primask, %0" :: "r"(primask) : "memory");
  return v;
}
