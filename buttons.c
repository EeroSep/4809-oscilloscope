#include "buttons.h"

#include "board.h"

#include <avr/interrupt.h>
#include <util/delay.h>

// Set by the interrupt when any button changes; cleared by buttons_pressed()
static volatile bool buttons_changed = false;

// Only wakes the main loop; buttons_pressed() reads the pins itself
ISR(PORTD_PORT_vect) {
    PORTD.INTFLAGS = BTN_ALL;
    buttons_changed = true;
}

void buttons_init(void) {
    PORTD.DIRCLR = BTN_ALL;
    // Interrupt on both edges so a press or release wakes the CPU
    PORTD.PIN5CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
    PORTD.PIN6CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
    PORTD.PIN7CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
}

bool buttons_pending(void) { return buttons_changed; }

uint8_t buttons_pressed(void) {
    static uint8_t prev = BTN_ALL; // All released

    buttons_changed = false; // Clear before reading so no edge is missed
    const uint8_t now = PORTD.IN & BTN_ALL;
    if (now == prev) {
        return 0;
    }
    const uint8_t pressed = prev & ~now; // High to low
    prev = now;
    _delay_ms(20); // Debounce: ignore contact bounce
    return pressed;
}
