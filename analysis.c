#include "analysis.h"

#include "board.h"
#include "display.h"
#include "sampler.h"

// A crossing counts only after the signal has been this far on the other
// side of the level, so noise near the level doesn't trigger
#define HYSTERESIS 5

uint8_t find_trigger(uint8_t level, uint8_t offset, bool rising_edge) {
    const volatile uint8_t* results = sampler_samples();
    bool armed = false;
    // Stop where the window drawn from this trigger would run past the end
    for (uint8_t i = offset; i <= SAMPLE_COUNT - SCREEN_W + offset; i++) {
        if (rising_edge) {
            if (results[i] <= level - HYSTERESIS) {
                armed = true;
            } else if (armed && results[i] > level + HYSTERESIS) {
                return i;
            }
        } else {
            if (results[i] >= level + HYSTERESIS) {
                armed = true;
            } else if (armed && results[i] < level - HYSTERESIS) {
                return i;
            }
        }
    }
    return NO_TRIGGER;
}

uint8_t range(const volatile uint8_t* buf, uint8_t len) {
    uint8_t min = buf[0], max = min;
    for (uint8_t i = 1; i < len; i++) {
        uint8_t v = buf[i]; // Read the volatile buffer once
        if (v < min) {
            min = v;
        } else if (v > max) {
            max = v;
        }
    }
    return max - min;
}

uint32_t measure_freq(uint8_t level, uint32_t period_ticks) {
    const volatile uint8_t* results = sampler_samples();
    bool armed = false;
    uint8_t count = 0, first = 0, last = 0;
    for (uint8_t i = 0; i < SAMPLE_COUNT; i++) {
        if (results[i] <= level - HYSTERESIS) {
            armed = true;
        } else if (armed && results[i] > level + HYSTERESIS) {
            armed = false;
            if (count == 0) {
                first = i;
            }
            last = i;
            count++;
        }
    }
    if (count < 2) {
        return 0; // less than one full period visible
    }
    // (count-1) periods took (last-first) samples
    uint32_t ticks = (uint32_t)(last - first) * period_ticks;
    return F_CPU * (count - 1) / ticks;
}
