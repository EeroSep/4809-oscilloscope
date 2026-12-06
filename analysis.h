/**
 * Measurements on the captured samples (sampler_samples()). Values are in
 * ADC counts, 0-255.
 */

#ifndef ANALYSIS_H
#define ANALYSIS_H

#include <stdbool.h>
#include <stdint.h>

#define NO_TRIGGER 255 // Returned by find_trigger() when there is none

// Index of the first crossing of level, in the given direction, that leaves
// room for a whole screen of samples with the trigger at screen column
// offset. NO_TRIGGER if there is none.
uint8_t find_trigger(uint8_t level, uint8_t offset, bool rising_edge);

// Difference between the largest and smallest value; len must be at least 1
uint8_t range(const volatile uint8_t* buf, uint8_t len);

// Frequency in Hz from the rising crossings of level, with period_ticks CPU
// clock ticks between samples. 0 if less than one full period is visible.
uint32_t measure_freq(uint8_t level, uint32_t period_ticks);

#endif
