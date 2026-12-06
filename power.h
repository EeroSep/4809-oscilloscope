/**
 * Power saving: IDLE sleep between interrupts, and dimming the display after
 * a while without button presses. The RTC periodic interrupt ticks once a
 * second to time the inactivity.
 */

#ifndef POWER_H
#define POWER_H

#include <stdbool.h>

// Screen dims after this long without a button press
#define DIM_AFTER_S 30
#define CONTRAST_NORMAL 0xCF // Same as display_init()
#define CONTRAST_DIM 0x00    // Lowest brightness

// Starts the inactivity timer and selects IDLE sleep
void power_init(void);

// Sleeps until the next interrupt. Call with interrupts disabled, right after
// checking that there is no work: it enables them and sleeps in one step, so
// an interrupt arriving after the check still wakes the CPU.
void power_sleep(void);

// Dims the display once DIM_AFTER_S has passed without a press
void power_update(void);

// Call on every button press. Restarts the inactivity timer, and returns true
// if the display was dimmed: that press only brightens it and should be
// ignored otherwise.
bool power_wake(void);

#endif
