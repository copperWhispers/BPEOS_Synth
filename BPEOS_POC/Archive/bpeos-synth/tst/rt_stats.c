/* rt_stats.c - run-time statistics clock for vTaskGetRunTimeStats (OS-03, TST-03).
 * DWT CYCCNT / 256 = 656 kHz at 168 MHz: fine-grained, wraps after about 1.8 h. */
#include <stdint.h>
#include "board.h"
void rt_stats_timer_init(void) {
  DEMCR |= 1u << 24;          /* TRCENA */
  DWT_CYCCNT = 0;
  DWT_CTRL |= 1u;             /* CYCCNTENA */
}
uint32_t rt_stats_counter(void) { return DWT_CYCCNT >> 8; }
