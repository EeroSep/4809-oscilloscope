#include "power.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <stdint.h>

#include "buttons.h"
#include "display.h"

extern volatile bool samples_taken; // In main.c

static volatile uint8_t idle_seconds = 0; // Since the last button press
static bool dimmed = false;

// Inactivity timer: the RTC periodic interrupt ticks once a second
ISR(RTC_PIT_vect) {
    RTC.PITINTFLAGS = RTC_PI_bm;
    if (idle_seconds < UINT8_MAX) {
        idle_seconds++;
    }
}

void power_init(void) {
    RTC.CLKSEL = RTC_CLKSEL_INT1K_gc; // 1.024 kHz from the internal 32 kHz
    while (RTC.PITSTATUS & RTC_CTRLBUSY_bm) {
        // PITCTRLA can't be written while it is syncing
    }
    RTC.PITCTRLA = RTC_PERIOD_CYC1024_gc | RTC_PITEN_bm; // 1024 cycles = 1 s
    RTC.PITINTCTRL = RTC_PI_bm;

    // IDLE keeps the timers, ADC and event system running, so sampling
    // continues while the CPU sleeps
    set_sleep_mode(SLEEP_MODE_IDLE);
}

void sleep_until_work(void) {
    cli();
    if (!samples_taken && !buttons_changed) {
        sleep_enable();
        // The instruction after sei runs before any pending interrupt, so a
        // wake-up can't be lost between the check above and the sleep
        sei();
        sleep_cpu();
        sleep_disable();
    }
    sei();
}

void power_update(void) {
    if (!dimmed && idle_seconds >= DIM_AFTER_S) {
        display_set_contrast(CONTRAST_DIM);
        dimmed = true;
    }
}

bool power_wake(void) {
    idle_seconds = 0;
    if (!dimmed) {
        return false;
    }
    display_set_contrast(CONTRAST_NORMAL);
    dimmed = false;
    return true;
}
