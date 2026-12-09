#include "display.h"

#include <string.h>

#include "characters.h"
#include "ssd1306.h"
#include "twi.h"

#define GRAPHICS_FIRST_PAGE (SCREEN_H / 8 - GRAPHICS_H / 8)

static uint8_t graphics_fb[SCREEN_W * GRAPHICS_H / 8] = {0};

// Sets the area that following data bytes fill, in horizontal addressing mode
static void set_window(uint8_t first_col, uint8_t last_col, uint8_t first_page,
                       uint8_t last_page) {
    const uint8_t cmd[] = {SSD1306_CONTROL_COMMAND,
                           SSD1306_SET_COLUMN_ADDRESS,
                           first_col,
                           last_col,
                           SSD1306_SET_PAGE_ADDRESS,
                           first_page,
                           last_page};
    twi_send(SSD1306_ADDR, cmd, sizeof(cmd));
}

void display_init(void) {
    static const uint8_t init_seq[] = {
        // Most of this is copied from "Adafruit_SSD1306" library
        SSD1306_CONTROL_COMMAND,
        SSD1306_SET_DISPLAY_OFF,
        SSD1306_SET_DISPLAY_CLOCK_DIVIDE,
        0x80, // Same as adafruit library
        SSD1306_SET_MULTIPLEX_RATIO,
        SCREEN_H - 1,
        SSD1306_SET_DISPLAY_OFFSET,
        0x00,
        SSD1306_SET_DISPLAY_START_LINE | 0,
        SSD1306_CHARGE_PUMP_SETTING,
        SSD1306_CHARGE_PUMP_SETTING_ENABLE,
        SSD1306_SET_MEMORY_ADDRESSING_MODE,
        SSD1306_SET_MEMORY_ADDRESSING_MODE_HORIZONTAL,
        SSD1306_SET_SEGMENT_REMAP_REMAPPED,
        SSD1306_SET_COM_OUTPUT_SCAN_REMAPPED,
        SSD1306_SET_COM_PINS,
        0x12,
        SSD1306_SET_CONTRAST_CONTROL,
        0xCF,
        SSD1306_SET_PRECHARGE_PERIOD,
        0xF1,
        SSD1306_SET_VCOMH_DESELECT_LEVEL,
        0x40,
        SSD1306_ENTIRE_DISPLAY_RESUME,
        SSD1306_SET_NORMAL_DISPLAY,
        SSD1306_DEACTIVATE_SCROLL,
        SSD1306_SET_COLUMN_ADDRESS,
        0,
        SCREEN_W - 1,
        SSD1306_SET_PAGE_ADDRESS,
        0,
        SCREEN_H / 8 - 1,
        SSD1306_SET_DISPLAY_ON,
    };
    twi_send(SSD1306_ADDR, init_seq, sizeof(init_seq));
    display_clear();
}

void display_clear(void) {
    set_window(0, SCREEN_W - 1, 0, SCREEN_H / 8 - 1);
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    for (uint16_t i = 0; i < SCREEN_W * SCREEN_H / 8; i++) {
        twi_write_byte(0x00);
    }
    twi_stop();
}

void display_draw_image(const image_t* image, uint8_t x, uint8_t page) {
    if (image->width == 0 || image->pages == 0 || x >= SCREEN_W ||
        page >= SCREEN_H / 8 || image->width > SCREEN_W - x ||
        image->pages > SCREEN_H / 8 - page) {
        return;
    }
    set_window(x, x + image->width - 1, page, page + image->pages - 1);
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    twi_write(image->data, (uint16_t)image->width * image->pages);
    twi_stop();
}

void display_set_contrast(uint8_t contrast) {
    const uint8_t cmd[] = {SSD1306_CONTROL_COMMAND,
                           SSD1306_SET_CONTRAST_CONTROL, contrast};
    twi_send(SSD1306_ADDR, cmd, sizeof(cmd));
}

void display_text(uint8_t line, uint8_t col, const char* text) {
    if (line >= TEXT_LINES || col > SCREEN_W - 6) {
        return;
    }
    set_window(col, SCREEN_W - 1, line, line);
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    while (*text != '\0' && col <= SCREEN_W - 6) {
        twi_write(get_glyph(*text), 5);
        twi_write_byte(0x00); // 1 empty col
        col += 6;
        text++;
    }
    // Blank the rest of the line so a longer previous text doesn't remain
    while (col < SCREEN_W) {
        twi_write_byte(0x00);
        col++;
    }
    twi_stop();
}

void display_clear_graphics(void) {
    memset(graphics_fb, 0, sizeof(graphics_fb));
}

void display_set_pixel(uint8_t x, uint8_t y) {
    if (x >= SCREEN_W || y >= GRAPHICS_H) {
        return;
    }
    // Datasheet 10.1.3 figure 10-1
    uint16_t byte_index = (y / 8) * SCREEN_W + x;
    uint8_t bit_index = y % 8;
    graphics_fb[byte_index] |= (1 << bit_index);
}

void display_flush(void) {
    set_window(0, SCREEN_W - 1, GRAPHICS_FIRST_PAGE, SCREEN_H / 8 - 1);
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    twi_write(graphics_fb, sizeof(graphics_fb));
    twi_stop();
}
