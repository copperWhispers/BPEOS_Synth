/* fault.c - debug support for the port (TST-02): HardFault report, FreeRTOS hooks, configASSERT.
 * Everything here prints with interrupts off through the polled console path, then halts with
 * LD2 flickering at ~8 Hz so a crash is visible without the console.
 * In gdb after a halt: `p fault_task`, `p assert_file`, `p assert_line`, `p/x fault_frame`. */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "bsp.h"
#include "console_uart.h"

volatile const char *assert_file;
volatile int assert_line;
volatile const char *fault_task;
volatile uint32_t fault_frame[8];          /* r0 r1 r2 r3 r12 lr pc xpsr */

static void puts_p(const char *s) { const char *e = s; while (*e) e++; console_write_polled(s, (size_t)(e - s)); }
static void hex_p(const char *label, uint32_t v) {
  char b[20] = { ' ', ' ' }; int n = 2;
  while (*label && n < 8) b[n++] = *label++;
  b[n++] = '='; b[n++] = '0'; b[n++] = 'x';
  for (int i = 7; i >= 0; i--) b[n++] = "0123456789ABCDEF"[(v >> (4 * i)) & 0xFu];
  console_write_polled(b, (size_t)n);
}
/* Crashed: flicker LD2 at ~8 Hz forever (interrupts are off, so this is a busy loop). */
static void halt(void) {
  for (;;) {
    LED_TOGGLE();
    for (volatile uint32_t i = 0; i < 1500000u; i++) { }
  }
}

/* Naked entry: pick MSP or PSP (task) from EXC_RETURN bit 2, pass the stacked frame to C. */
__attribute__((naked)) void HardFault_Handler(void) {
  __asm volatile(
    " tst lr, #4      \n"
    " ite eq          \n"
    " mrseq r0, msp   \n"
    " mrsne r0, psp   \n"
    " b hardfault_report \n");
}

__attribute__((used)) void hardfault_report(uint32_t *sf) {
  __asm volatile("cpsid i");
  for (int i = 0; i < 8; i++) fault_frame[i] = sf[i];
  puts_p("\r\n*** HARDFAULT ***\r\n");
  hex_p("PC", sf[6]); hex_p("LR", sf[5]); hex_p("xPSR", sf[7]); puts_p("\r\n");
  hex_p("CFSR", SCB_CFSR); hex_p("HFSR", SCB_HFSR); hex_p("MMFAR", SCB_MMFAR); hex_p("BFAR", SCB_BFAR);
  puts_p("\r\nLook up PC: arm-none-eabi-addr2line -e build/bpeos-synth.elf <PC>\r\n");
  halt();
}

void vApplicationStackOverflowHook(TaskHandle_t t, char *name) {
  (void)t;
  __asm volatile("cpsid i");
  fault_task = name;
  puts_p("\r\n*** STACK OVERFLOW in task "); puts_p(name); puts_p(" ***\r\n");
  halt();
}

void vApplicationMallocFailedHook(void) {
  __asm volatile("cpsid i");
  puts_p("\r\n*** MALLOC FAILED: raise configTOTAL_HEAP_SIZE ***\r\n");
  halt();
}

void bpeos_assert_failed(const char *file, int line) {
  __asm volatile("cpsid i");
  assert_file = file; assert_line = line;
  puts_p("\r\n*** configASSERT "); puts_p(file);
  char l[12]; int n = 0, v = line; char r[12]; int k = 0;
  do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 10);
  l[n++] = ':'; while (k) l[n++] = r[--k];
  console_write_polled(l, (size_t)n); puts_p(" ***\r\n");
  halt();
}
