/**
 * Signal capture on PD0 (AIN0). TCA0 overflows once per sample and starts an
 * ADC conversion through the event system; the ADC interrupt stores the
 * 8-bit results. A capture fills the whole buffer, then TCA0 stops until
 * sampler_start().
 */

#ifndef SAMPLER_H
#define SAMPLER_H

#include <stdbool.h>
#include <stdint.h>

#define SAMPLE_COUNT 255 // Max for uint8_t indexes

extern volatile uint8_t results[SAMPLE_COUNT];
extern volatile bool samples_taken; // Set when a capture is complete

// Sets up the ADC, TCA0 and the event system, and starts the first capture
void sampler_init(void);

// Sets the sample rate so that one screen width covers scale_ms
void sampler_set_scale(uint8_t scale_ms);

// Starts the next capture
void sampler_start(void);

// Time between samples, in CPU clock ticks
uint32_t sampler_period_ticks(void);

#endif
