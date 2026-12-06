#include "test_signal.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "board.h"

ISR(TCB2_INT_vect) {
    TCB2.INTFLAGS = TCB_CAPT_bm;
    PORTC.OUTTGL = PIN0_bm;
}

void test_signal_init(void) {
    PORTC.DIRSET = PIN0_bm;
    TCB2.CCMP = F_CPU / (2 * TEST_SIGNAL_HZ) - 1; // Two toggles per period
    TCB2.CTRLB = TCB_CNTMODE_INT_gc;              // Periodic interrupt mode
    TCB2.INTCTRL = TCB_CAPT_bm;
    TCB2.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}

void test_signal_set(bool on) {
    if (on) {
        TCB2.CTRLA |= TCB_ENABLE_bm;
    } else {
        TCB2.CTRLA &= ~TCB_ENABLE_bm;
        PORTC.OUTCLR = PIN0_bm;
    }
}
