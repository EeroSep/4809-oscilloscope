#include "test_signal.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "asm_regs.h"
#include "board.h"

#define HALF_PERIOD (F_CPU / (2 * TEST_SIGNAL_HZ) - 1) // Two toggles per period

ISR(TCB2_INT_vect) {
    asm volatile("ldi r24, TCB_CAPT_bm \n"
                 "sts TCB2_INTFLAGS, r24 \n" // Clear the interrupt flag
                 "ldi r24, 1 << 0 \n"        // pin 0 bm
                 "sts PORTC_OUTTGL, r24 \n"  // Toggle PC0
                 ::
                     : "r24", "memory");
}

void test_signal_init(void) {
    asm volatile("sbi VPORTC_DIR, 0 \n" // PC0 is an output
                                        // 16-bit register lo and high bytes
                 "ldi r24, lo8(%[half]) \n"
                 "sts TCB2_CCMPL, r24 \n"
                 "ldi r24, hi8(%[half]) \n"
                 "sts TCB2_CCMPH, r24 \n"
                 "ldi r24, TCB_CNTMODE_INT_gc \n" // Periodic interrupt mode
                 "sts TCB2_CTRLB, r24 \n"
                 "ldi r24, TCB_CAPT_bm \n"
                 "sts TCB2_INTCTRL, r24 \n"
                 "ldi r24, TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm \n"
                 "sts TCB2_CTRLA, r24 \n" ::[half] "n"(HALF_PERIOD)
                 : "r24", "memory");
}

void test_signal_set(bool on) {
    asm volatile("lds r24, TCB2_CTRLA \n"
                 "tst %[on] \n"
                 "breq 1f \n"                // Jump forward to 1: if off
                 "sbr r24, TCB_ENABLE_bm \n" // On: start the timer
                 "sts TCB2_CTRLA, r24 \n"
                 "rjmp 2f \n"
                 "1: \n"
                 "cbr r24, TCB_ENABLE_bm \n" // Off: stop the timer
                 "sts TCB2_CTRLA, r24 \n"
                 "cbi VPORTC_OUT, 0 \n" // PC0 low
                 "2: \n" ::[on] "r"(on)
                 : "r24", "memory");
}
