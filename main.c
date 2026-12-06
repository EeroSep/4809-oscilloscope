/**
 * TWI screen: PA2, PA3
 * Signal input: PD0
 * Test signal output: PC0 (1 kHz square wave)
 * Buttons: PD7 (left), PD6 (middle), PD5 (right)
 */

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <avr/xmega.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define F_CPU 20000000UL // Set by init_clock(); needs VDD >= 4.5 V
#include <util/delay.h>

#include "display.h"
#include "twi.h"

#define TWI_SCL_HZ 400000UL

// Buttons on PORTD, active low
#define BTN_LEFT PIN7_bm
#define BTN_MIDDLE PIN6_bm
#define BTN_RIGHT PIN5_bm
#define BTN_ALL (BTN_LEFT | BTN_MIDDLE | BTN_RIGHT)

// Screen dims after this long without a button press
#define DIM_AFTER_S 30
#define CONTRAST_NORMAL 0xCF // Same as display_init()
#define CONTRAST_DIM 0x00 // Lowest brightness

#define NO_TRIGGER 255     // For trig mode
#define VDD_CENTIVOLTS 500 // ADC reference (VDD); measure it

volatile uint8_t results[255] = {0}; // Max for uint8_t indexes
volatile uint8_t results_index = 0;
volatile bool samples_taken = false;
volatile bool buttons_changed = false;
volatile uint8_t idle_seconds = 0; // Since the last button press
static const uint8_t x_scale_ms[] = {1, 2, 5, 10, 20, 50, 100, 200};

typedef enum {
    SET_X_SCALE,
    SET_TRIG_LEVEL,
    SET_TRIG_OFFSET,
    SET_TRIG_EDGE,
    SET_TRIG_MODE,
    SET_STOP,
    SET_TEST_SIG,
    SET_COUNT
} setting_t;

typedef enum { TRIG_AUTO, TRIG_NORMAL, TRIG_SINGLE } trig_mode_t;

typedef struct {
    setting_t current;
    uint8_t x_scale_index;
    uint8_t trigger_level;
    int8_t trigger_offset; // Trigger column relative to screen centre
    bool rising_edge;
    trig_mode_t trig_mode;
    bool stopped;
    bool test_sig_on;
} scope_config_t;

ISR(ADC0_RESRDY_vect) {
    ADC0.INTFLAGS = ADC_RESRDY_bm;     // Clear the interrupt flag
    results[results_index] = ADC0.RES; // Read the ADC result
    results_index++;
    if (results_index >= sizeof(results)) {
        samples_taken = true;
        results_index = 0;
        TCA0.SINGLE.CTRLA &= ~TCA_SINGLE_ENABLE_bm;
    }
}

void init_clock() {
    // Run from the 20 MHz oscillator undivided (the default divides by 6)
    _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, 0);
}

void init_adc() {
    ADC0.CTRLA = ADC_RESSEL_8BIT_gc;
    ADC0.CTRLC = ADC_REFSEL_VDDREF_gc;
    ADC0.CTRLC |= ADC_PRESC_DIV16_gc; // 1.25 MHz, max is 2 MHz at 8 bits
    ADC0.MUXPOS = ADC_MUXPOS_AIN0_gc; // Select input channel AIN0, pin PD0
    ADC0.EVCTRL = ADC_STARTEI_bm;     // Enable event system start trigger
    ADC0.INTCTRL = ADC_RESRDY_bm;
    ADC0.CTRLA |= ADC_ENABLE_bm;
}

void init_TCA0() {
    TCA0.SINGLE.CTRLA =
        TCA_SINGLE_CLKSEL_DIV1_gc; // Set clock source to system clock
    // Period is set by set_horizontal_scale()
    TCA0.SINGLE.CTRLA |= TCA_SINGLE_ENABLE_bm; // Enable the timer
}

void init_EVSYS() {
    EVSYS.CHANNEL0 = EVSYS_GENERATOR_TCA0_OVF_LUNF_gc; // Set event channel 0 to
                                                       // TCA0 overflow
    EVSYS.USERADC0 =
        EVSYS_CHANNEL_CHANNEL0_gc; // Set ADC0 to use event channel 0
}

// Only wakes the main loop; it reads the pins itself
ISR(PORTD_PORT_vect) {
    PORTD.INTFLAGS = BTN_ALL;
    buttons_changed = true;
}

void init_gpio() {
    PORTD.DIRCLR = BTN_ALL;
    // Interrupt on both edges so a press or release wakes the CPU
    PORTD.PIN5CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
    PORTD.PIN6CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
    PORTD.PIN7CTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
}

// Inactivity timer: the RTC periodic interrupt ticks once a second
ISR(RTC_PIT_vect) {
    RTC.PITINTFLAGS = RTC_PI_bm;
    if (idle_seconds < UINT8_MAX) {
        idle_seconds++;
    }
}

void init_inactivity_timer() {
    RTC.CLKSEL = RTC_CLKSEL_INT1K_gc; // 1.024 kHz from the internal 32 kHz
    while (RTC.PITSTATUS & RTC_CTRLBUSY_bm) {
        // PITCTRLA can't be written while it is syncing
    }
    RTC.PITCTRLA = RTC_PERIOD_CYC1024_gc | RTC_PITEN_bm; // 1024 cycles = 1 s
    RTC.PITINTCTRL = RTC_PI_bm;
}

// IDLE keeps the timers, ADC and event system running, so sampling continues
void init_sleep() { set_sleep_mode(SLEEP_MODE_IDLE); }

// Sleeps until an interrupt, unless there is already work to do
void sleep_until_work() {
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

// Square wave calibration output / test signal
#define TEST_SIGNAL_HZ 1000

ISR(TCB2_INT_vect) {
    TCB2.INTFLAGS = TCB_CAPT_bm;
    PORTC.OUTTGL = PIN0_bm;
}

void init_test_signal() {
    PORTC.DIRSET = PIN0_bm;
    TCB2.CCMP = F_CPU / (2 * TEST_SIGNAL_HZ) - 1; // Two toggles per period
    TCB2.CTRLB = TCB_CNTMODE_INT_gc;              // Periodic interrupt mode
    TCB2.INTCTRL = TCB_CAPT_bm;
    TCB2.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}

void set_horizontal_scale(uint8_t scale_ms) {
    uint16_t period = scale_ms * F_CPU / (SCREEN_W * 1000UL);
    TCA0.SINGLE.PER = period;
}

void set_vertical_scale() {}

uint8_t find_trigger(const uint8_t trigger_level, const uint8_t offset,
                     const bool rising_edge) {
    bool armed = false;
    const uint8_t hysteresis = 5;
    // Stop where the window drawn from this trigger would run past the end
    for (uint8_t i = offset; i <= sizeof(results) - SCREEN_W + offset; i++) {
        if (rising_edge) {
            if (results[i] <= trigger_level - hysteresis) {
                armed = true;
            } else if (armed && results[i] > trigger_level + hysteresis) {
                return i;
            }
        } else {
            if (results[i] >= trigger_level + hysteresis) {
                armed = true;
            } else if (armed && results[i] < trigger_level - hysteresis) {
                return i;
            }
        }
    }
    return NO_TRIGGER;
}

// Screen column of the trigger point
static uint8_t trigger_x(const scope_config_t* sc) {
    return SCREEN_W / 2 + sc->trigger_offset;
}

// Difference between the largest and smallest value
uint8_t range(const volatile uint8_t* buf, uint8_t len) {
    uint8_t min = buf[0], max = min; // len must be at least 1
    for (uint8_t i = 1; i < len; i++) {
        uint8_t v = buf[i]; // Read the volatile buffer once
        if (v < min) {
            min = v;
        } else if (v > max) {
            max = v;
        }
    }
    return max - min;
}

// Writes an ADC reading as "X.YY" volts and the '\0'; out needs 5 chars
void format_volts(uint8_t counts, char* out) {
    uint16_t cv = (uint32_t)counts * VDD_CENTIVOLTS / 255;
    out[0] = '0' + cv / 100;
    out[1] = '.';
    out[2] = '0' + cv / 10 % 10;
    out[3] = '0' + cv % 10;
    out[4] = '\0';
}

#define VALUE_COL 72 // 12 chars in, after the longest label

void draw_setting(const scope_config_t* sc) {
    static const char* const mode_names[] = {"AUTO", "NORMAL", "SINGLE"};
    char num[8]; // Fits "200 ms"
    const char* label = "";
    const char* value = num;

    switch (sc->current) {
    case SET_X_SCALE:
        label = "X SCALE";
        utoa(x_scale_ms[sc->x_scale_index], num, 10);
        strcat(num, " ms");
        break;
    case SET_TRIG_LEVEL:
        label = "TRIG LEVEL";
        format_volts(sc->trigger_level, num);
        strcat(num, " V");
        break;
    case SET_TRIG_OFFSET:
        label = "TRIG OFFSET";
        itoa(sc->trigger_offset, num, 10);
        break;
    case SET_TRIG_EDGE:
        label = "TRIG EDGE";
        value = sc->rising_edge ? "RISE" : "FALL";
        break;
    case SET_TRIG_MODE:
        label = "TRIG MODE";
        value = mode_names[sc->trig_mode];
        break;
    case SET_STOP:
        label = "STOP";
        value = sc->stopped ? "ON" : "OFF";
        break;
    case SET_TEST_SIG:
        label = "TEST SIG";
        value = sc->test_sig_on ? "ON" : "OFF";
        break;
    default:
        return;
    }
    // Label first: display_text clears to the end of the line, then the value
    // is written over the cleared part
    display_text(0, 0, label);
    display_text(0, VALUE_COL, value);
}

void adjust_setting(scope_config_t* sc, int8_t dir) {
    switch (sc->current) {
    case SET_X_SCALE: {
        int8_t new_scale = sc->x_scale_index + dir;
        if (new_scale >= 0 && new_scale < (int8_t)sizeof(x_scale_ms)) {
            sc->x_scale_index = new_scale;
            set_horizontal_scale(x_scale_ms[new_scale]);
        }
        break;
    }
    case SET_TRIG_LEVEL: {
        int16_t new_trig = sc->trigger_level + 4 * dir;
        if (new_trig >= 5 && new_trig <= 250) {
            sc->trigger_level = new_trig;
        }
        break;
    }
    case SET_TRIG_OFFSET: {
        // Trigger point must stay inside the 128 px window
        int16_t new_offset = sc->trigger_offset + 2 * dir;
        if (new_offset >= -SCREEN_W / 2 && new_offset <= SCREEN_W / 2 - 1) {
            sc->trigger_offset = new_offset;
        }
        break;
    }
    case SET_TRIG_EDGE:
        sc->rising_edge = !sc->rising_edge;
        break;
    case SET_TRIG_MODE:
        sc->trig_mode = (sc->trig_mode + 3 + dir) % 3;
        break;
    case SET_STOP:
        sc->stopped = !sc->stopped;
        if (!sc->stopped) {
            TCA0.SINGLE.CTRLA |= TCA_SINGLE_ENABLE_bm;
        }
        break;
    case SET_TEST_SIG:
        sc->test_sig_on = !sc->test_sig_on;
        if (sc->test_sig_on) {
            TCB2.CTRLA |= TCB_ENABLE_bm;
        } else {
            TCB2.CTRLA &= ~TCB_ENABLE_bm;
            PORTC.OUTCLR = PIN0_bm;
        }
        break;
    default:
        break;
    }
    draw_setting(sc);
}

bool draw_signal_to_buffer(const scope_config_t* sc) {
    const uint8_t trigger_col = trigger_x(sc);
    uint8_t trigger_point =
        find_trigger(sc->trigger_level, trigger_col, sc->rising_edge);
    if (trigger_point == NO_TRIGGER) {
        if (sc->trig_mode != TRIG_AUTO) {
            return false;
        }
        trigger_point = trigger_col;
    }
    display_clear_graphics();
    const uint8_t start_index = trigger_point - trigger_col;
    uint8_t prev_y = 0;
    for (uint8_t i = 0; i < SCREEN_W; i++) {
        uint8_t value = results[i + start_index];
        uint8_t y = (GRAPHICS_H - 1) - (value * (GRAPHICS_H - 1) / 255);
        if (i == 0) {
            prev_y = y;
        }
        // Draw a vertical line between the previous point and the
        // current point
        uint8_t y_min = (y < prev_y) ? y : prev_y;
        uint8_t y_max = (y > prev_y) ? y : prev_y;
        for (uint8_t j = y_min; j <= y_max; j++) {
            display_set_pixel(i, j);
        }
        prev_y = y;
    }
    // Dotted vertical line at the trigger offset
    for (uint8_t y = 0; y < GRAPHICS_H; y += 2) {
        display_set_pixel(trigger_col, y);
    }
    // Dotted horizontal line at the trigger level, scaled like the waveform
    const uint8_t level_y =
        (GRAPHICS_H - 1) - (sc->trigger_level * (GRAPHICS_H - 1) / 255);
    for (uint8_t x = 0; x < SCREEN_W; x += 2) {
        display_set_pixel(x, level_y);
    }
    return true;
}

uint32_t measure_freq(uint8_t level) {
    const uint8_t hysteresis = 5;
    bool armed = false;
    uint8_t count = 0, first = 0, last = 0;
    for (uint8_t i = 0; i < sizeof(results); i++) {
        if (results[i] <= level - hysteresis) {
            armed = true;
        } else if (armed && results[i] > level + hysteresis) {
            armed = false;
            if (count == 0) {
                first = i;
            }
            last = i;
            count++;
        }
    }
    if (count < 2) {
        return 0; // less than one full period visible
    }
    // (count-1) periods took (last-first) samples, each (PER+1)/F_CPU seconds
    uint32_t ticks = (uint32_t)(last - first) * (TCA0.SINGLE.PER + 1);
    return F_CPU * (count - 1) / ticks;
}

void draw_stats(const scope_config_t* sc) {
    // Last shown values; start with an impossible frequency so the first
    // call always draws
    static uint32_t last_freq = UINT32_MAX;
    static uint8_t last_span = 0;

    const uint32_t freq = measure_freq(sc->trigger_level);
    const uint8_t span = range(results, sizeof(results));
    if (freq == last_freq && span == last_span) {
        return; // Nothing changed, skip the TWI transfer
    }
    last_freq = freq;
    last_span = span;

    // Build the whole line first so it is sent with one display_text
    char line[22]; // 21 chars fit on a line + '\0'
    ultoa(freq, line, 10);
    uint8_t n = strlen(line);
    memcpy(line + n, " Hz", 3);
    n += 3;
    while (n < 10) { // Vpp starts at char 10 (col 60)
        line[n++] = ' ';
    }
    format_volts(span, line + n);
    memcpy(line + n + 4, " Vpp", 5); // 5 = includes the '\0'
    display_text(1, 0, line);
}

int main() {
    init_clock();
    init_gpio();
    twi_init(TWI_BAUD(F_CPU, TWI_SCL_HZ));
    display_init();
    init_adc();
    init_TCA0();
    init_EVSYS();
    init_test_signal();
    init_inactivity_timer();
    init_sleep();
    sei();

    scope_config_t config = {.current = SET_X_SCALE,
                             .x_scale_index = 1,
                             .trigger_level = 128,
                             .trigger_offset = 0,
                             .rising_edge = true,
                             .trig_mode = TRIG_AUTO,
                             .stopped = false,
                             .test_sig_on = true};

    set_horizontal_scale(x_scale_ms[config.x_scale_index]);

    uint8_t prev_buttons = BTN_ALL; // All released
    bool dimmed = false;
    draw_setting(&config);
    while (true) {
        sleep_until_work();

        if (!dimmed && idle_seconds >= DIM_AFTER_S) {
            display_set_contrast(CONTRAST_DIM);
            dimmed = true;
        }

        buttons_changed = false; // Clear before reading so no edge is missed
        uint8_t buttons = PORTD.IN & BTN_ALL;
        if (buttons != prev_buttons) {
            uint8_t pressed = prev_buttons & ~buttons; // High to low
            prev_buttons = buttons;

            if (pressed) {
                idle_seconds = 0;
                if (dimmed) {
                    // The first press only brightens the screen
                    display_set_contrast(CONTRAST_NORMAL);
                    dimmed = false;
                    pressed = 0;
                }
            }

            if (pressed & BTN_RIGHT) {
                adjust_setting(&config, +1);
            }
            if (pressed & BTN_MIDDLE) {
                adjust_setting(&config, -1);
            }
            if (pressed & BTN_LEFT) {
                config.current = (config.current + 1) % SET_COUNT;
                draw_setting(&config);
            }
            _delay_ms(20); // Debounce: ignore contact bounce
        }

        if (samples_taken) {
            samples_taken = false;
            if (draw_signal_to_buffer(&config)) {
                display_flush();
                draw_stats(&config);
                if (config.trig_mode == TRIG_SINGLE) {
                    config.stopped = true; // Freeze after trigger captured
                    config.current = SET_STOP;
                    draw_setting(&config);
                }
            }
            if (!config.stopped) {
                TCA0.SINGLE.CTRLA |= TCA_SINGLE_ENABLE_bm;
            }
        }
    }

    return 0;
}
