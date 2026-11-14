/* display - SSD1306 128x64 OLED on I2C1 (polled, 100 kHz). Text UI: 8 rows x 21 characters,
 * 5x7 font, upper case. Rows are drawn into a RAM framebuffer; display_flush() sends only the
 * rows (SSD1306 "pages") that changed, so a status update costs ~12 ms of I2C per changed row.
 * Not thread-safe: call from one task only (UiTask). */
#ifndef DISPLAY_H
#define DISPLAY_H
#include <stdbool.h>
#define DISPLAY_ROWS 8
#define DISPLAY_COLS 21
bool display_init(void);                         /* false = no ACK from 0x3C (check wiring) */
void display_row(unsigned row, const char *text); /* pad/truncate to 21 chars; marks row dirty */
void display_flush(void);                        /* send dirty rows; no-op if the display is absent */
bool display_ok(void);
#endif
