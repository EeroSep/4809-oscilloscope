#include "splash.h"

#include <stdint.h>

#include "board.h"
#include <util/delay.h> // After board.h, which defines F_CPU

#include "display.h"
#include "logo.h"
#include "power.h" // CONTRAST_NORMAL

#define SPLASH_MS 2200
#define LOGO_X 10
#define LOGO_PAGE 2

// Logo fade-in: the contrast ramps from 0 up to normal. Brightness looks
// roughly logarithmic to the eye, so the ramp is quadratic to make the fade
// look even instead of jumping up early and then barely changing.
#define FADE_STEPS 16
#define FADE_STEP_MS 50

// Loading bar under the logo: three blocks stepping through a row of slots
// in a rounded outline, with one empty step before they wrap around
#define SLOTS 15
#define BLOCKS 3
#define BLOCK_W 5
#define BLOCK_GAP 2
#define BLOCK_STEP (BLOCK_W + BLOCK_GAP)
#define BAR_W (SLOTS * BLOCK_STEP - BLOCK_GAP + 4) // 1 px outline + 1 px gap
#define BAR_PAGES 2
#define BAR_X ((SCREEN_W - BAR_W) / 2)
#define BAR_TOP 3 // Outline rows, counted from the bar's first page
#define BAR_BOTTOM 12
// Steps in a cycle, counted by the leading block's slot. At the last one all
// blocks are past the end, so the bar is empty.
#define POSITIONS (SLOTS + BLOCKS)
#define BAR_STEP_MS 100

static void set_bar_pixel(uint8_t* buf, uint8_t x, uint8_t y) {
    buf[(y / 8) * BAR_W + x] |= 1 << (y % 8);
}

// Draws the loading bar with the leading block in slot head. The blocks
// behind it that would fall left of slot 0 are not drawn.
static void draw_loading_bar(uint8_t head) {
    uint8_t buf[BAR_W * BAR_PAGES] = {0};

    // Outline, leaving out the corner pixels to round it
    for (uint8_t x = 1; x < BAR_W - 1; x++) {
        set_bar_pixel(buf, x, BAR_TOP);
        set_bar_pixel(buf, x, BAR_BOTTOM);
    }
    for (uint8_t y = BAR_TOP + 1; y < BAR_BOTTOM; y++) {
        set_bar_pixel(buf, 0, y);
        set_bar_pixel(buf, BAR_W - 1, y);
    }

    for (uint8_t b = 0; b < BLOCKS; b++) {
        if (b > head || head - b >= SLOTS) {
            continue;
        }
        uint8_t left = 2 + (head - b) * BLOCK_STEP;
        for (uint8_t x = left; x < left + BLOCK_W; x++) {
            for (uint8_t y = BAR_TOP + 2; y <= BAR_BOTTOM - 2; y++) {
                set_bar_pixel(buf, x, y);
            }
        }
    }

    const image_t frame = {.width = BAR_W, .pages = BAR_PAGES, .data = buf};
    display_draw_image(&frame, BAR_X, LOGO_PAGE + logo.pages);
}

void splash_show(void) {
    display_set_contrast(0);
    display_draw_image(&logo, LOGO_X, LOGO_PAGE);
    for (uint8_t step = 1; step <= FADE_STEPS; step++) {
        _delay_ms(FADE_STEP_MS);
        uint16_t sq = step * step;
        display_set_contrast(CONTRAST_NORMAL * sq / (FADE_STEPS * FADE_STEPS));
    }
    uint8_t head = 0;
    _delay_ms(500);
    for (uint8_t i = 0; i < SPLASH_MS / BAR_STEP_MS; i++) {
        draw_loading_bar(head);
        _delay_ms(BAR_STEP_MS);
        head = (head + 1) % POSITIONS;
    }
    display_clear();
    _delay_ms(1000);
}
