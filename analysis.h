/**
 * Measurements on a buffer of samples. Values are in ADC counts, 0-255.
 * Pure calculations: no hardware, no global state.
 */

#ifndef ANALYSIS_H
#define ANALYSIS_H

#include <stdbool.h>
#include <stdint.h>

#define NO_TRIGGER 255 // Returned by find_trigger() when there is none

// Index of the first crossing of level in the given direction, searching
// indexes first to last (last must be below NO_TRIGGER). NO_TRIGGER if none.
uint8_t find_trigger(const volatile uint8_t* buf, uint8_t first, uint8_t last,
                     uint8_t level, bool rising_edge);

// Difference between the largest and smallest value; len must be at least 1
uint8_t range(const volatile uint8_t* buf, uint8_t len);

// Frequency in Hz from the rising crossings of level, with period_ticks CPU
// clock ticks between samples. 0 if less than one full period is visible.
uint32_t measure_freq(const volatile uint8_t* buf, uint8_t len, uint8_t level,
                      uint32_t period_ticks);

#endif
