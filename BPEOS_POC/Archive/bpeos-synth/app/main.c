/* main.c - BPEOS synth on FreeRTOS (NUCLEO-F446RE, 168 MHz). The only file that knows about both
 * the RTOS and the drivers: drivers hand over plain ISR callbacks, and this file turns them into
 * task notifications, stream-buffer writes and queue sends.
 *
 *   Task          Prio  Wakes on                         Job
 *   AudioTask      5    DMA half/full notification       render 64 frames (1.33 ms deadline)
 *   MidiTask       4    sb_midi stream buffer            parse MIDI, notes -> AudioTask, CC -> params
 *   ControlTask    3    every 10 ms                      pots -> params (only when they move)
 *   UiTask         2    q_ui_evt                         waveform menu, display
 *   StorageTask    1    (TODO request queue)             QSPI flash
 *   LoggerTask     1    every 5 s                        run-time stats, stack, heap, error counters
 *   Tmr Svc        2    kernel                           heartbeat software timer (LD2, 1 Hz)
 */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "stream_buffer.h"
#include "timers.h"
#include "bsp.h"
#include "app_config.h"
#include "console_uart.h"
#include "midi_uart.h"
#include "i2s_audio.h"
#include "display.h"
#include "controls.h"
#include "qspi_flash.h"
#include "midi.h"
#include "synth.h"

_Static_assert(PRIO_DMA_AUDIO >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY &&
               PRIO_MIDI_UART >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY &&
               PRIO_EXTI >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY,
               "an ISR that calls FreeRTOS is above the syscall ceiling");

/* ---- kernel objects ---- */
static StreamBufferHandle_t sb_midi;    /* USART1 ISR -> MidiTask, raw bytes */
static QueueHandle_t q_note_evt;        /* MidiTask -> AudioTask, midi_msg_t (notes, bend, all-off) */
static QueueHandle_t q_ui_evt;          /* button EXTI -> UiTask, button_t (no producer yet) */
static QueueHandle_t q_params;          /* -> AudioTask, synth_params_t, length 1 + xQueueOverwrite */
static SemaphoreHandle_t m_console;     /* newlib printf is not reentrant: one task formats at a time */
static TimerHandle_t tmr_heartbeat;
static TaskHandle_t h_audio, h_midi, h_ctrl, h_ui, h_store, h_log;

static bool g_hse;
static volatile uint32_t underruns, midi_drops;
static synth_params_t params = { WAVE_SINE, 1.0f, 0.0f, 0.5f };   /* guarded by a critical section */

/* printf only formats into the console ring buffer, so the mutex is held for microseconds. */
#define LOG(...) do { xSemaphoreTake(m_console, portMAX_DELAY); printf(__VA_ARGS__); xSemaphoreGive(m_console); } while (0)

/* ---- shared synth parameters: edit under a critical section, then post a snapshot ---- */
typedef enum { PARAM_CUTOFF, PARAM_RESONANCE, PARAM_VOLUME } param_t;
static void params_post(void) {
  taskENTER_CRITICAL();
  synth_params_t snap = params;
  taskEXIT_CRITICAL();
  xQueueOverwrite(q_params, &snap);
}
static void param_set(param_t p, float x) {
  taskENTER_CRITICAL();
  if (p == PARAM_CUTOFF) params.cutoff = 0.01f + 0.99f * x;
  else if (p == PARAM_RESONANCE) params.resonance = x;
  else params.volume = x;
  taskEXIT_CRITICAL();
  params_post();
}
static wave_t wave_set(int w) {
  taskENTER_CRITICAL();
  params.wave = (wave_t)(((w % WAVE_COUNT) + WAVE_COUNT) % WAVE_COUNT);
  wave_t now = params.wave;
  taskEXIT_CRITICAL();
  params_post();
  display_show_wave(synth_wave_name(now));
  return now;
}

/* ---- ISR -> task glue ---- */
static void on_audio_half(uint32_t half) {            /* DMA1_Stream4 ISR */
  BaseType_t woken = pdFALSE;
  xTaskNotifyFromISR(h_audio, 1u << half, eSetBits, &woken);   /* bit0 = half 0 free, bit1 = half 1 */
  portYIELD_FROM_ISR(woken);
}
static void on_midi_byte(uint8_t b) {                 /* USART1 ISR */
  BaseType_t woken = pdFALSE;
  if (xStreamBufferSendFromISR(sb_midi, &b, 1, &woken) != 1) midi_drops++;
  portYIELD_FROM_ISR(woken);
}

/* ---- tasks ---- */
static void apply_events(void) {
  midi_msg_t m; synth_params_t p;
  while (xQueueReceive(q_note_evt, &m, 0) == pdTRUE) {
    switch (m.type) {
      case MIDI_NOTE_ON:   synth_note_on(m.d1, m.d2); break;
      case MIDI_NOTE_OFF:  synth_note_off(m.d1); break;
      case MIDI_PITCHBEND: synth_pitch_bend((uint16_t)((m.d2 << 7) | m.d1)); break;
      case MIDI_CC:        synth_all_off(); break;              /* only 120/123 are queued here */
      default: break;
    }
  }
  if (xQueueReceive(q_params, &p, 0) == pdTRUE) synth_set_params(&p);
}

static void AudioTask(void *arg) {
  (void)arg;
  synth_init((float)AUDIO_FS);
  apply_events();                                     /* take the initial params */
#if BOOT_TEST_TONE
  uint32_t tone_blocks = AUDIO_FS / AUDIO_BLOCK;      /* 750 blocks = 1 s */
  synth_note_on(69, 100);                             /* A4 = 440 Hz */
#endif
  synth_render(&audio_buf[0], AUDIO_BLOCK);           /* prefill both halves */
  synth_render(&audio_buf[AUDIO_BLOCK * 2], AUDIO_BLOCK);
  audio_i2s_init(g_hse, on_audio_half, PRIO_DMA_AUDIO);
  audio_i2s_start();
  for (;;) {
    uint32_t bits = 0;
    /* Block until the DMA ISR frees a half. A 10 ms timeout means the DMA stopped. */
    if (xTaskNotifyWait(0, 0xFFFFFFFFu, &bits, pdMS_TO_TICKS(10)) != pdTRUE) { underruns++; continue; }
    if (bits == 3u) underruns++;                      /* both halves pending: we were late */
    apply_events();
    TRACE_HIGH();
    for (uint32_t h = 0; h < 2; h++)
      if (bits & (1u << h)) synth_render(&audio_buf[h * AUDIO_BLOCK * 2], AUDIO_BLOCK);
    TRACE_LOW();
#if BOOT_TEST_TONE
    if (tone_blocks && --tone_blocks == 0) synth_note_off(69);
#endif
  }
}

static void MidiTask(void *arg) {
  (void)arg;
  midi_parser_t mp; midi_msg_t m; uint8_t buf[32];
  midi_parser_init(&mp);
  midi_uart_init(on_midi_byte, PRIO_MIDI_UART);
  for (;;) {
    size_t n = xStreamBufferReceive(sb_midi, buf, sizeof buf, portMAX_DELAY);
    for (size_t i = 0; i < n; i++) {
      if (!midi_parse_byte(&mp, buf[i], &m)) continue;
      bool to_audio = false;
      switch (m.type) {
        case MIDI_NOTE_ON: case MIDI_NOTE_OFF: case MIDI_PITCHBEND: to_audio = true; break;
        case MIDI_PROGRAM: wave_set(m.d1); break;
        case MIDI_CC:
          if (m.d1 == CC_CUTOFF) param_set(PARAM_CUTOFF, (float)m.d2 / 127.0f);
          else if (m.d1 == CC_RESONANCE) param_set(PARAM_RESONANCE, (float)m.d2 / 127.0f);
          else if (m.d1 == CC_VOLUME) param_set(PARAM_VOLUME, (float)m.d2 / 127.0f);
          else if (m.d1 == CC_ALL_SOUND_OFF || m.d1 == CC_ALL_NOTES_OFF) to_audio = true;
          break;
        default: break;
      }
      if (to_audio && xQueueSend(q_note_evt, &m, 0) != pdTRUE) midi_drops++;
#if LOG_MIDI
      LOG("MIDI %02X ch%u %u %u\r\n", m.type, m.channel + 1u, m.d1, m.d2);
#endif
    }
  }
}

static void ControlTask(void *arg) {                  /* pots: post only when one moves */
  (void)arg;
  uint16_t pot[4], last[4] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    controls_read_pots(pot);
    for (unsigned i = 0; i < 3; i++) {
      int d = (int)pot[i] - (int)last[i];
      if (last[i] == 0xFFFF || d > 16 || d < -16) {   /* ~0.4 % deadband against ADC noise */
        last[i] = pot[i];
        param_set((param_t)i, (float)pot[i] / 4095.0f);
      }
    }
    vTaskDelayUntil(&t, pdMS_TO_TICKS(10));
  }
}

static void UiTask(void *arg) {
  (void)arg;
  button_t b;
  display_init();
  display_show_wave(synth_wave_name(params.wave));
  for (;;) {
    if (xQueueReceive(q_ui_evt, &b, portMAX_DELAY) != pdTRUE) continue;
    if (b == BTN_UP)   wave_set((int)params.wave + 1);
    if (b == BTN_DOWN) wave_set((int)params.wave - 1);
  }
}

static void StorageTask(void *arg) {
  (void)arg;
  qspi_flash_init();
  LOG("QSPI JEDEC ID %06lX (stub until the flash is wired)\r\n", (unsigned long)qspi_flash_jedec_id());
  for (;;) vTaskDelay(portMAX_DELAY);                 /* TODO: profile load/save request queue */
}

static void LoggerTask(void *arg) {                   /* R7 / TST-03: stats every 5 s */
  (void)arg;
  static char stats[640];
  TaskHandle_t const *hs[] = { &h_audio, &h_midi, &h_ctrl, &h_ui, &h_store, &h_log };
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    vTaskGetRunTimeStats(stats);
    xSemaphoreTake(m_console, portMAX_DELAY);
    printf("--- task  abs-time  %%cpu ---\r\n%s", stats);
    printf("underruns %lu  midi_drops %lu  uart_err %lu  con_drop %lu  voices %u\r\n",
           (unsigned long)underruns, (unsigned long)midi_drops, (unsigned long)midi_uart_errors,
           (unsigned long)console_dropped(), synth_active_voices());
    printf("heap free %u (min %u)  stack HWM words:", (unsigned)xPortGetFreeHeapSize(),
           (unsigned)xPortGetMinimumEverFreeHeapSize());
    for (unsigned i = 0; i < sizeof hs / sizeof hs[0]; i++)
      printf(" %s=%u", pcTaskGetName(*hs[i]), (unsigned)uxTaskGetStackHighWaterMark(*hs[i]));
    printf("\r\n");
    xSemaphoreGive(m_console);
  }
}

static void heartbeat(TimerHandle_t t) { (void)t; LED_TOGGLE(); }   /* runs in the timer task */

int main(void) {
  g_hse = bsp_clock_init();
  bsp_gpio_init();
  console_init(PRIO_CONSOLE);
  printf("\r\nBPEOS synth on %s, %s, FreeRTOS %s\r\n", BOARD_NAME,
         g_hse ? "HSE 8 MHz bypass" : "HSI fallback (sample rate ~1 % off)", tskKERNEL_VERSION_NUMBER);
  controls_init();

  sb_midi    = xStreamBufferCreate(128, 1);
  q_note_evt = xQueueCreate(16, sizeof(midi_msg_t));
  q_ui_evt   = xQueueCreate(8, sizeof(button_t));
  q_params   = xQueueCreate(1, sizeof(synth_params_t));
  m_console  = xSemaphoreCreateMutex();
  tmr_heartbeat = xTimerCreate("hb", pdMS_TO_TICKS(500), pdTRUE, NULL, heartbeat);
  configASSERT(sb_midi && q_note_evt && q_ui_evt && q_params && m_console && tmr_heartbeat);
  params_post();

  BaseType_t ok = pdPASS;
  ok &= xTaskCreate(AudioTask,   "audio", 512, NULL, 5, &h_audio);
  ok &= xTaskCreate(MidiTask,    "midi",  384, NULL, 4, &h_midi);
  ok &= xTaskCreate(ControlTask, "ctrl",  256, NULL, 3, &h_ctrl);
  ok &= xTaskCreate(UiTask,      "ui",    256, NULL, 2, &h_ui);
  ok &= xTaskCreate(StorageTask, "store", 384, NULL, 1, &h_store);
  ok &= xTaskCreate(LoggerTask,  "log",   512, NULL, 1, &h_log);
  configASSERT(ok == pdPASS);
  xTimerStart(tmr_heartbeat, 0);

  vTaskStartScheduler();                              /* only returns if idle/timer task creation failed */
  for (;;) { }
}
