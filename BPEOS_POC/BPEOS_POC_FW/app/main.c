/* main.c - BPEOS synth on FreeRTOS (NUCLEO-F446RE, 168 MHz). The only file that knows about both
 * the RTOS and the drivers: drivers hand over plain ISR callbacks, and this file turns them into
 * task notifications, stream-buffer writes and queue sends.
 *
 *   Task          Prio  Wakes on                         Job
 *   AudioTask      5    DMA half/full notification       render 64 frames (1.33 ms deadline)
 *   MidiTask       4    sb_midi stream buffer            parse MIDI, notes -> AudioTask, CC -> params
 *   ControlTask    3    every 10 ms                      pot -> cutoff, debounced buttons -> UiTask
 *   UiTask         2    q_ui_evt or 200 ms               waveform menu, OLED status screen
 *   StorageTask    1    (TODO request queue)             flash, profiles
 *   LoggerTask     1    every 5 s                        run-time stats, stacks, heap, audio health
 *   Tmr Svc        2    kernel                           LD2 status pattern (software timer, 100 ms)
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
               PRIO_MIDI_UART >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY,
               "an ISR that calls FreeRTOS is above the syscall ceiling");

/* ---- kernel objects ---- */
static StreamBufferHandle_t sb_midi;    /* USART1 ISR -> MidiTask, raw bytes */
static QueueHandle_t q_note_evt;        /* MidiTask -> AudioTask, midi_msg_t (notes, bend, all-off) */
static QueueHandle_t q_ui_evt;          /* ControlTask -> UiTask, button_t */
static QueueHandle_t q_params;          /* -> AudioTask, synth_params_t, length 1 + xQueueOverwrite */
static SemaphoreHandle_t m_console;     /* newlib printf is not reentrant: one task formats at a time */
static TimerHandle_t tmr_heartbeat;
static TaskHandle_t h_audio, h_midi, h_ctrl, h_ui, h_store, h_log;

/* ---- shared state (single writer each; readers only display it) ---- */
static bool g_hse;
static volatile uint32_t underruns, midi_drops;
static volatile int audio_state;        /* 0 starting, 1 running, -1 PLLI2S failed, -2 DMA not running */
static volatile uint8_t last_note = 0xFF, last_vel;
static synth_params_t params = { WAVE_SINE, 1.0f, 0.0f, DEFAULT_VOLUME };   /* guarded by a critical section */

/* printf only formats into the console ring buffer, so the mutex is held for microseconds. */
#define LOG(...) do { xSemaphoreTake(m_console, portMAX_DELAY); printf(__VA_ARGS__); xSemaphoreGive(m_console); } while (0)

/* ---- synth parameters: edit under a critical section, then post a snapshot ---- */
typedef enum { PARAM_CUTOFF, PARAM_RESONANCE, PARAM_VOLUME } param_t;
static void params_post(void) {
  taskENTER_CRITICAL();
  synth_params_t snap = params;
  taskEXIT_CRITICAL();
  xQueueOverwrite(q_params, &snap);
}
static void param_set(param_t p, float x) {          /* x = 0..1 */
  taskENTER_CRITICAL();
  if (p == PARAM_CUTOFF) params.cutoff = 0.005f + 0.995f * x * x;   /* squared: more travel at the dark end */
  else if (p == PARAM_RESONANCE) params.resonance = x;
  else params.volume = x;
  taskEXIT_CRITICAL();
  params_post();
}
static void wave_set(int w) {
  taskENTER_CRITICAL();
  params.wave = (wave_t)(((w % WAVE_COUNT) + WAVE_COUNT) % WAVE_COUNT);
  taskEXIT_CRITICAL();
  params_post();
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

/* ---- AudioTask ---- */
static bool tone_on;                                  /* bring-up test tone currently sounding */
static void apply_events(void) {
  midi_msg_t m; synth_params_t p;
  while (xQueueReceive(q_note_evt, &m, 0) == pdTRUE) {
    switch (m.type) {
      case MIDI_NOTE_ON:
        if (tone_on) { synth_note_off(69); tone_on = false; }   /* first real note ends the test tone */
        synth_note_on(m.d1, m.d2); break;
      case MIDI_NOTE_OFF:  synth_note_off(m.d1); break;
      case MIDI_PITCHBEND: synth_pitch_bend((uint16_t)((m.d2 << 7) | m.d1)); break;
      case MIDI_CC:        synth_all_off(); tone_on = false; break;   /* only 120/123 are queued here */
      default: break;
    }
  }
  if (xQueueReceive(q_params, &p, 0) == pdTRUE) synth_set_params(&p);
}

static void AudioTask(void *arg) {
  (void)arg;
  synth_init((float)AUDIO_FS);
  apply_events();                                     /* take the initial params */
#if TEST_TONE_MODE
  synth_note_on(69, 110);                             /* A4 = 440 Hz */
  tone_on = true;
#endif
#if TEST_TONE_MODE == 1
  uint32_t tone_blocks = AUDIO_FS / AUDIO_BLOCK;      /* 750 blocks = 1 s */
#endif
  synth_render(&audio_buf[0], AUDIO_BLOCK);           /* prefill both halves */
  synth_render(&audio_buf[AUDIO_BLOCK * 2], AUDIO_BLOCK);
  if (audio_i2s_init(g_hse, on_audio_half, PRIO_DMA_AUDIO) != 0) {
    audio_state = -1;
    LOG("AUDIO: PLLI2S did not lock - no audio\r\n");
    vTaskSuspend(NULL);
  }
  audio_i2s_start();
  for (;;) {
    uint32_t bits = 0;
    /* Block until the DMA ISR frees a half. A 10 ms timeout means the DMA stopped. */
    if (xTaskNotifyWait(0, 0xFFFFFFFFu, &bits, pdMS_TO_TICKS(10)) != pdTRUE) {
      underruns++;
      if (audio_state != -2 && audio_i2s_halves() == 0) { audio_state = -2; LOG("AUDIO: DMA not running\r\n"); }
      continue;
    }
    if (audio_state != 1) { audio_state = 1; LOG("AUDIO: I2S DMA running, BCK 3.072 MHz, LRCK 48 kHz\r\n"); }
    if (bits == 3u) underruns++;                      /* both halves pending: we were late */
    apply_events();
    TRACE_HIGH();
    for (uint32_t h = 0; h < 2; h++)
      if (bits & (1u << h)) synth_render(&audio_buf[h * AUDIO_BLOCK * 2], AUDIO_BLOCK);
    TRACE_LOW();
#if TEST_TONE_MODE == 1
    if (tone_on && tone_blocks && --tone_blocks == 0) { synth_note_off(69); tone_on = false; }
#endif
  }
}

/* ---- MidiTask ---- */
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
        case MIDI_NOTE_ON: last_note = m.d1; last_vel = m.d2; to_audio = true; break;
        case MIDI_NOTE_OFF: case MIDI_PITCHBEND: to_audio = true; break;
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

/* ---- ControlTask: pot -> cutoff (smoothed, deadband), buttons -> UiTask (3-sample debounce) ---- */
static void ControlTask(void *arg) {
  (void)arg;
  controls_init();
  uint32_t pot_avg = (uint32_t)controls_read_pot() << 4, pot_sent = 0xFFFF;
  uint32_t stable = 0, last_raw = 0, count = 0;
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    pot_avg += controls_read_pot() - (pot_avg >> 4);  /* IIR, 16 samples */
    uint32_t pot = pot_avg >> 4;
    if (pot_sent == 0xFFFF || pot > pot_sent + 24 || pot + 24 < pot_sent) {
      pot_sent = pot;
      param_set(PARAM_CUTOFF, (float)pot / 4095.0f);
    }
    uint32_t raw = controls_read_buttons();
    count = (raw == last_raw) ? count + 1 : 0;
    last_raw = raw;
    if (count == 3) {                                 /* 30 ms stable */
      uint32_t pressed = raw & ~stable;
      stable = raw;
      for (button_t b = BTN_UP; b <= BTN_DOWN; b++)
        if (pressed & BTN_MASK(b)) xQueueSend(q_ui_evt, &b, 0);
    }
    vTaskDelayUntil(&t, pdMS_TO_TICKS(10));
  }
}

/* ---- UiTask: OLED status screen ---- */
static char *put_u(char *p, unsigned v) {             /* tiny itoa: no printf in this task */
  char t[10]; int n = 0;
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (n) *p++ = t[--n];
  *p = 0;
  return p;
}
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

static void UiTask(void *arg) {
  (void)arg;
  char line[24];
  button_t b;
  if (!display_init()) LOG("OLED: no ACK at 0x3C - check SCL/SDA/VCC\r\n");
  display_row(0, "BPEOS SYNTH");
  for (;;) {
    if (xQueueReceive(q_ui_evt, &b, pdMS_TO_TICKS(200)) == pdTRUE) {
      if (b == BTN_UP)   wave_set((int)params.wave + 1);
      if (b == BTN_DOWN) wave_set((int)params.wave - 1);
    }
    char *p = put_s(line, "WAVE   "); put_s(p, synth_wave_name(params.wave));
    display_row(2, line);
    p = put_s(line, "CUTOFF "); p = put_u(p, (unsigned)(params.cutoff * 100.0f + 0.5f)); put_s(p, "%");
    display_row(3, line);
    p = put_s(line, "VOICES "); put_u(p, synth_active_voices());
    display_row(4, line);
    p = put_s(line, "NOTE   ");
    if (last_note == 0xFF) put_s(p, "-");
    else { p = put_u(p, last_note); p = put_s(p, " VEL "); put_u(p, last_vel); }
    display_row(5, line);
    p = put_s(line, "AUDIO  ");
    if (audio_state == 1) { p = put_s(p, "OK  UND "); put_u(p, underruns); }
    else put_s(p, audio_state == 0 ? "STARTING" : audio_state == -1 ? "PLL FAIL" : "NO DMA");
    display_row(7, line);
    display_flush();
  }
}

/* ---- StorageTask ---- */
static void StorageTask(void *arg) {
  (void)arg;
  qspi_flash_init();
  for (;;) vTaskDelay(portMAX_DELAY);                 /* TODO: flash driver, LittleFS, profiles */
}

/* ---- LoggerTask: stats every 5 s (TST-03) ---- */
static void LoggerTask(void *arg) {
  (void)arg;
  static char stats[640];
  TaskHandle_t const *hs[] = { &h_audio, &h_midi, &h_ctrl, &h_ui, &h_store, &h_log };
  uint32_t last_halves = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    uint32_t h = audio_i2s_halves();
    vTaskGetRunTimeStats(stats);
    xSemaphoreTake(m_console, portMAX_DELAY);
    printf("--- task  abs-time  %%cpu ---\r\n%s", stats);
    printf("audio %lu blocks/s (expect 750)  underruns %lu  dma_err %lu  voices %u\r\n",
           (unsigned long)((h - last_halves) / 5u), (unsigned long)underruns,
           (unsigned long)audio_i2s_dma_errors(), synth_active_voices());
    printf("midi_drops %lu  uart_err %lu  con_drop %lu  oled %s\r\n", (unsigned long)midi_drops,
           (unsigned long)midi_uart_errors, (unsigned long)console_dropped(), display_ok() ? "ok" : "absent");
    printf("heap free %u (min %u)  stack HWM words:", (unsigned)xPortGetFreeHeapSize(),
           (unsigned)xPortGetMinimumEverFreeHeapSize());
    for (unsigned i = 0; i < sizeof hs / sizeof hs[0]; i++)
      printf(" %s=%u", pcTaskGetName(*hs[i]), (unsigned)uxTaskGetStackHighWaterMark(*hs[i]));
    printf("\r\n");
    xSemaphoreGive(m_console);
    last_halves = h;
  }
}

/* LD2 status pattern, 100 ms timer (runs in the timer task):
 *   1 Hz even blink   = running, audio OK (or still starting)
 *   5 Hz blink        = running, but audio failed (PLLI2S lock or DMA): read the console
 *   ~8 Hz flicker     = crashed: HardFault / stack overflow / assert (tst/fault.c), console has details */
static void heartbeat(TimerHandle_t t) {
  (void)t;
  static unsigned n;
  if (audio_state < 0 || ++n >= 5) { n = 0; LED_TOGGLE(); }
}

int main(void) {
  g_hse = bsp_clock_init();
  bsp_gpio_init();
  console_init(PRIO_CONSOLE);
  printf("\r\nBPEOS synth v0.2 on %s, %s, FreeRTOS %s\r\n", BOARD_NAME,
         g_hse ? "HSE 8 MHz bypass" : "HSI fallback (sample rate ~1 % off)", tskKERNEL_VERSION_NUMBER);

  sb_midi    = xStreamBufferCreate(128, 1);
  q_note_evt = xQueueCreate(16, sizeof(midi_msg_t));
  q_ui_evt   = xQueueCreate(8, sizeof(button_t));
  q_params   = xQueueCreate(1, sizeof(synth_params_t));
  m_console  = xSemaphoreCreateMutex();
  tmr_heartbeat = xTimerCreate("hb", pdMS_TO_TICKS(100), pdTRUE, NULL, heartbeat);
  configASSERT(sb_midi && q_note_evt && q_ui_evt && q_params && m_console && tmr_heartbeat);
  params_post();

  BaseType_t ok = pdPASS;
  ok &= xTaskCreate(AudioTask,   "audio", 512, NULL, 5, &h_audio);
  ok &= xTaskCreate(MidiTask,    "midi",  384, NULL, 4, &h_midi);
  ok &= xTaskCreate(ControlTask, "ctrl",  256, NULL, 3, &h_ctrl);
  ok &= xTaskCreate(UiTask,      "ui",    384, NULL, 2, &h_ui);
  ok &= xTaskCreate(StorageTask, "store", 256, NULL, 1, &h_store);
  ok &= xTaskCreate(LoggerTask,  "log",   512, NULL, 1, &h_log);
  configASSERT(ok == pdPASS);
  xTimerStart(tmr_heartbeat, 0);

  vTaskStartScheduler();                              /* only returns if idle/timer task creation failed */
  for (;;) { }
}
