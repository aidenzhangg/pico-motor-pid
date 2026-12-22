// oled.h - SSD1306 128x64 OLED over I2C0 (GP4 = SDA, GP5 = SCL).
//
// The screen is 8 horizontal strips ("pages"), each 8 pixels tall. Text is drawn
// into a copy in memory, then sent one page at a time so no call takes long.

#ifndef OLED_H
#define OLED_H

#include <stdbool.h>

#define OLED_WIDTH    128
#define OLED_PAGES    8
#define OLED_COLUMNS  21   // characters per line (6 pixels each)

bool oled_init(void);                        // false if no display answers
void oled_clear(void);                       // clear the copy in memory
void oled_text(int page, const char *text);  // draw one line of text into it
void oled_send_page(int page);               // send one page to the screen

#endif // OLED_H
