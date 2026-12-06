/**
 * Three push buttons on PORTD, active low, with internal pull-ups.
 * A pin-change interrupt wakes the CPU on every press and release.
 */

#ifndef BUTTONS_H
#define BUTTONS_H

#include <avr/io.h>
#include <stdbool.h>
#include <stdint.h>

#define BTN_LEFT PIN7_bm
#define BTN_MIDDLE PIN6_bm
#define BTN_RIGHT PIN5_bm
#define BTN_ALL (BTN_LEFT | BTN_MIDDLE | BTN_RIGHT)

// Set by the interrupt when any button changes; cleared by buttons_pressed()
extern volatile bool buttons_changed;

void buttons_init(void);

// Returns the buttons pressed since the last call (BTN_* bits), 0 if none.
// Waits 20 ms for contact bounce whenever a button has changed.
uint8_t buttons_pressed(void);

#endif
