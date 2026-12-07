#include "sampler.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "asm_regs.h"
#include "board.h"
#include "display.h"

static volatile uint8_t results[SAMPLE_COUNT] = {0};
static volatile uint8_t results_index = 0;
static volatile bool samples_taken = false; // Set when a capture is complete

ISR(ADC0_RESRDY_vect) {
    ADC0.INTFLAGS = ADC_RESRDY_bm;     // Clear the interrupt flag
    results[results_index] = ADC0.RES; // Read the ADC result
    results_index++;
    if (results_index >= SAMPLE_COUNT) {
        samples_taken = true;
        results_index = 0;
        asm volatile("lds r24, TCA0_SINGLE_CTRLA \n"    // Read
                     "cbr r24, TCA_SINGLE_ENABLE_bm \n" // Clear the enable bit
                     "sts TCA0_SINGLE_CTRLA, r24 \n"    // timer stopped
                     ::
                         : "r24", "memory");
    }
}

static void init_adc(void) {
    asm volatile("ldi r24, ADC_RESSEL_8BIT_gc \n"
                 "sts ADC0_CTRLA, r24 \n"
                 // 1.25 MHz, max is 2 MHz at 8 bits
                 "ldi r24, ADC_REFSEL_VDDREF_gc | ADC_PRESC_DIV16_gc \n"
                 "sts ADC0_CTRLC, r24 \n"
                 "ldi r24, ADC_MUXPOS_AIN0_gc \n" // Input AIN0, pin PD0
                 "sts ADC0_MUXPOS, r24 \n"
                 "ldi r24, ADC_STARTEI_bm \n" // Start on an event system event
                 "sts ADC0_EVCTRL, r24 \n"
                 "ldi r24, ADC_RESRDY_bm \n" // Interrupt when a result is ready
                 "sts ADC0_INTCTRL, r24 \n"
                 "ldi r24, ADC_RESSEL_8BIT_gc | ADC_ENABLE_bm \n" // Enable last
                 "sts ADC0_CTRLA, r24 \n" ::
                     : "r24", "memory");
}

static void init_TCA0(void) {
    // Period is set by sampler_set_scale()
    asm volatile("ldi r24, 0 \n"
                 "sts TCA0_SINGLE_CTRLA, r24 \n" // Stop timer
                 "ldi r24, TCA_SINGLE_CLKSEL_DIV1_gc | TCA_SINGLE_ENABLE_bm\n"
                 "sts TCA0_SINGLE_CTRLA, r24 \n" // System clock and start
                 ::
                     : "r24", "memory");
}

static void init_EVSYS(void) {
    asm volatile(
        "ldi r24, EVSYS_GENERATOR_TCA0_OVF_LUNF_gc \n"
        "sts EVSYS_CHANNEL0, r24 \n" // Set event channel 0 to TCA0 overflow
        "ldi r24, EVSYS_CHANNEL_CHANNEL0_gc \n"
        "sts EVSYS_USERADC0, r24 \n" // Set ADC0 to use event channel 0
        ::
            : "r24", "memory");
}

void sampler_init(void) {
    init_adc();
    init_TCA0();
    init_EVSYS();
}

void sampler_set_scale(uint8_t scale_ms) {
    // One sample per screen column
    uint16_t period = scale_ms * F_CPU / (SCREEN_W * 1000UL);
    TCA0.SINGLE.PER = period;
}

void sampler_start(void) {
    asm volatile("lds r24, TCA0_SINGLE_CTRLA \n"    // Read
                 "sbr r24, TCA_SINGLE_ENABLE_bm \n" // set the enable bit
                 "sts TCA0_SINGLE_CTRLA, r24 \n"    // timer started
                 ::
                     : "r24", "memory");
}

bool sampler_has_capture(void) { return samples_taken; }

bool sampler_take_capture(void) {
    // No race with the interrupt: it only sets the flag at the end of a
    // capture, and the next capture waits for sampler_start()
    if (!samples_taken) {
        return false;
    }
    samples_taken = false;
    return true;
}

const volatile uint8_t* sampler_samples(void) { return results; }

uint32_t sampler_period_ticks(void) { return TCA0.SINGLE.PER + 1UL; }
