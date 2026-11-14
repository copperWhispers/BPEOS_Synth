/* display - SSD1306 128x64 over I2C1 (PB8/PB9). STUB: prints to the console until the driver exists. */
#ifndef DISPLAY_H
#define DISPLAY_H
int  display_init(void);
void display_show_wave(const char *name);
#endif
