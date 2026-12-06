#include "analysis.h"

#include "board.h"

// A crossing counts only after the signal has been this far on the other
// side of the level, so noise near the level doesn't trigger
#define HYSTERESIS 5

uint8_t find_trigger(const volatile uint8_t* buf, uint8_t first, uint8_t last,
                     uint8_t level, bool rising_edge) {
    bool armed = false;
    for (uint8_t i = first; i <= last; i++) {
        if (rising_edge) {
            if (buf[i] <= level - HYSTERESIS) {
                armed = true;
            } else if (armed && buf[i] > level + HYSTERESIS) {
                return i;
            }
        } else {
            if (buf[i] >= level + HYSTERESIS) {
                armed = true;
            } else if (armed && buf[i] < level - HYSTERESIS) {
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

uint32_t measure_freq(const volatile uint8_t* buf, uint8_t len, uint8_t level,
                      uint32_t period_ticks) {
    bool armed = false;
    uint8_t count = 0, first = 0, last = 0;
    for (uint8_t i = 0; i < len; i++) {
        if (buf[i] <= level - HYSTERESIS) {
            armed = true;
        } else if (armed && buf[i] > level + HYSTERESIS) {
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
