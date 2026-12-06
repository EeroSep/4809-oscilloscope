#include "waveform.h"

#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "display.h"
#include "sampler.h"

// Screen column of the trigger point
static uint8_t trigger_x(const scope_config_t* sc) {
    return SCREEN_W / 2 + sc->trigger_offset;
}

bool waveform_draw(const scope_config_t* sc) {
    const volatile uint8_t* samples = sampler_samples();
    const uint8_t trigger_col = trigger_x(sc);
    // Search only where a whole screen fits around the trigger: at least
    // trigger_col samples before it and the rest of the screen after it
    const uint8_t last = SAMPLE_COUNT - SCREEN_W + trigger_col;
    uint8_t trigger_point = find_trigger(samples, trigger_col, last,
                                         sc->trigger_level, sc->rising_edge);
    if (trigger_point == NO_TRIGGER) {
        if (sc->trig_mode != TRIG_AUTO) {
            return false;
        }
        trigger_point = trigger_col;
    }
    display_clear_graphics();
    const uint8_t start_index = trigger_point - trigger_col;
    uint8_t prev_y = 0;
    for (uint8_t i = 0; i < SCREEN_W; i++) {
        uint8_t value = samples[i + start_index];
        uint8_t y = (GRAPHICS_H - 1) - (value * (GRAPHICS_H - 1) / 255);
        if (i == 0) {
            prev_y = y;
        }
        // Draw a vertical line between the previous point and the
        // current point
        uint8_t y_min = (y < prev_y) ? y : prev_y;
        uint8_t y_max = (y > prev_y) ? y : prev_y;
        for (uint8_t j = y_min; j <= y_max; j++) {
            display_set_pixel(i, j);
        }
        prev_y = y;
    }
    // Dotted vertical line at the trigger offset
    for (uint8_t y = 0; y < GRAPHICS_H; y += 2) {
        display_set_pixel(trigger_col, y);
    }
    // Dotted horizontal line at the trigger level, scaled like the waveform
    const uint8_t level_y =
        (GRAPHICS_H - 1) - (sc->trigger_level * (GRAPHICS_H - 1) / 255);
    for (uint8_t x = 0; x < SCREEN_W; x += 2) {
        display_set_pixel(x, level_y);
    }
    return true;
}

void waveform_draw_stats(const scope_config_t* sc) {
    // Last shown values; start with an impossible frequency so the first
    // call always draws
    static uint32_t last_freq = UINT32_MAX;
    static uint8_t last_span = 0;

    const volatile uint8_t* samples = sampler_samples();
    const uint32_t freq = measure_freq(samples, SAMPLE_COUNT, sc->trigger_level,
                                       sampler_period_ticks());
    const uint8_t span = range(samples, SAMPLE_COUNT);
    if (freq == last_freq && span == last_span) {
        return; // Nothing changed, skip the TWI transfer
    }
    last_freq = freq;
    last_span = span;

    // Build the whole line first so it is sent with one display_text
    char line[22]; // 21 chars fit on a line + '\0'
    ultoa(freq, line, 10);
    uint8_t n = strlen(line);
    memcpy(line + n, " Hz", 3);
    n += 3;
    while (n < 10) { // Vpp starts at char 10 (col 60)
        line[n++] = ' ';
    }
    format_volts(span, line + n);
    memcpy(line + n + 4, " Vpp", 5); // 5 = includes the '\0'
    display_text(1, 0, line);
}
