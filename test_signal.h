/**
 * 1 kHz square wave on PC0 for testing and calibrating the scope. TCB2
 * interrupts twice per period and the interrupt toggles the pin.
 */

#ifndef TEST_SIGNAL_H
#define TEST_SIGNAL_H

#include <stdbool.h>

#define TEST_SIGNAL_HZ 1000

// Sets up PC0 and TCB2 and starts the signal
void test_signal_init(void);

// Turns the signal on or off; when off, PC0 stays low
void test_signal_set(bool on);

#endif
