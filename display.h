/**
 * Driver for a 128x64 SSD1306 panel split into two areas, as on the common
 * two-colour modules: two text lines in the top 16 rows (yellow) and a
 * graphics area in the remaining 48 rows (blue).
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

#define SCREEN_W 128
#define SCREEN_H 64
#define TEXT_LINES 2  // Yellow area, pages 0-1
#define GRAPHICS_H 48 // Blue area, pages 2-7

// Sends the SSD1306 init sequence and blanks the screen.
// The TWI bus must already be initialised.
void display_init(void);

// Blanks the whole screen
void display_clear(void);

// A bitmap in the panel's own layout: pages of 8 rows, each page a run of
// column bytes with the top row in bit 0
typedef struct {
    uint8_t width;       // Columns
    uint8_t pages;       // Height in 8-row pages
    const uint8_t* data; // width * pages bytes, page by page
} image_t;

// Draws an image straight to the screen with its top left corner at column x,
// page `page` (rows page * 8 onwards). Does nothing if it doesn't fit.
void display_draw_image(const image_t* image, uint8_t x, uint8_t page);

// Sets the panel brightness, 0-255. Lower values draw less current.
// display_init() sets it to 0xCF.
void display_set_contrast(uint8_t contrast);

// Writes text on a text line. Draws straight to the screen and blanks the
// rest of the line.
void display_text(uint8_t line, uint8_t col, const char* text);

// Graphics area: draw into a RAM buffer, then send it with display_flush().
// y counts from the top of the graphics area (0 to GRAPHICS_H - 1).
void display_clear_graphics(void);
void display_set_pixel(uint8_t x, uint8_t y);
void display_flush(void);

#endif
