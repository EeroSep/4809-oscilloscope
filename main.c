/**
 * TWI screen: PA2, PA3
 * Signal input: PD0
 * Test signal output: PC0 (1 kHz square wave)
 * Buttons: PD7 (left), PD6 (middle), PD5 (right)
 */

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/xmega.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define F_CPU 20000000UL // Set by init_clock(); needs VDD >= 4.5 V
#include <util/delay.h>

#include "characters.h"
#include "ssd1306.h"
#include "twi.h"

#define TWI_SCL_HZ 400000UL

#define SCREEN_W 128
#define SCREEN_H 64

// Buttons on PORTD, active low
#define BTN_LEFT PIN7_bm
#define BTN_MIDDLE PIN6_bm
#define BTN_RIGHT PIN5_bm
#define BTN_ALL (BTN_LEFT | BTN_MIDDLE | BTN_RIGHT)

#define NO_TRIGGER 255 // For trig mode
#define VDD_CV 500 // ADC reference (VDD) in hundredths of a volt; measure it

static uint8_t framebuffer[1024] = {0}; // Whole screen
static uint8_t signal_fb[768] = {0};    // pages 2-7 for signal
volatile uint8_t results[256] = {0};
volatile uint8_t results_index = 0;
volatile bool samples_taken = false;
static const uint8_t x_scale_ms[] = {1, 2, 5, 10, 20, 50, 100, 200};

typedef enum {
    SET_X_SCALE,
    SET_TRIG_LEVEL,
    SET_TRIG_OFFSET,
    SET_TRIG_EDGE,
    SET_TRIG_MODE,
    SET_STOP,
    SET_COUNT
} setting_t;

typedef enum { TRIG_AUTO, TRIG_NORMAL, TRIG_SINGLE } trig_mode_t;

typedef struct {
    setting_t current;
    uint8_t x_scale_index;
    uint8_t trigger_level;
    uint8_t trigger_offset;
    bool rising_edge;
    trig_mode_t trig_mode;
    bool stopped;
} scope_config_t;

void set_pixel(uint8_t x, uint8_t y, bool on);

ISR(ADC0_RESRDY_vect) {
    ADC0.INTFLAGS = ADC_RESRDY_bm;     // Clear the interrupt flag
    results[results_index] = ADC0.RES; // Read the ADC result
    results_index++;
    if (results_index >= 255) {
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

void init_gpio() {
    PORTD.DIRCLR = BTN_ALL;
    PORTD.PIN5CTRL = PORT_PULLUPEN_bm;
    PORTD.PIN6CTRL = PORT_PULLUPEN_bm;
    PORTD.PIN7CTRL = PORT_PULLUPEN_bm;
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
    for (uint8_t i = offset; i < sizeof(results) - (128 - offset); i++) {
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

void init_screen() {
    static const uint8_t init_seq[] = {
        // Most of this is copied from "Adafruit_SSD1306" library
        SSD1306_CONTROL_COMMAND,
        SSD1306_SET_DISPLAY_OFF,
        SSD1306_SET_DISPLAY_CLOCK_DIVIDE,
        0x80, // Same as adafruit library
        SSD1306_SET_MULTIPLEX_RATIO,
        SCREEN_H - 1,
        SSD1306_SET_DISPLAY_OFFSET,
        0x00,
        SSD1306_SET_DISPLAY_START_LINE | 0,
        SSD1306_CHARGE_PUMP_SETTING,
        SSD1306_CHARGE_PUMP_SETTING_ENABLE,
        SSD1306_SET_MEMORY_ADDRESSING_MODE,
        SSD1306_SET_MEMORY_ADDRESSING_MODE_HORIZONTAL,
        SSD1306_SET_SEGMENT_REMAP_REMAPPED,
        SSD1306_SET_COM_OUTPUT_SCAN_REMAPPED,
        SSD1306_SET_COM_PINS,
        0x12,
        SSD1306_SET_CONTRAST_CONTROL,
        0xCF,
        SSD1306_SET_PRECHARGE_PERIOD,
        0xF1,
        SSD1306_SET_VCOMH_DESELECT_LEVEL,
        0x40,
        SSD1306_ENTIRE_DISPLAY_RESUME,
        SSD1306_SET_NORMAL_DISPLAY,
        SSD1306_DEACTIVATE_SCROLL,
        SSD1306_SET_COLUMN_ADDRESS,
        0,
        SCREEN_W - 1,
        SSD1306_SET_PAGE_ADDRESS,
        0,
        SCREEN_H / 8 - 1,
        SSD1306_SET_DISPLAY_ON,
    };
    twi_send(SSD1306_ADDR, init_seq, sizeof(init_seq));
}

void set_pixel(uint8_t x, uint8_t y, bool on) {
    if (x >= 128 || y >= 64) {
        return;
    }
    // Datasheet 10.1.3 figure 10-1
    uint16_t byte_index = (y / 8) * 128 + x;
    uint8_t bit_index = y % 8;
    if (on) {
        framebuffer[byte_index] |= (1 << bit_index);
    } else {
        framebuffer[byte_index] &= ~(1 << bit_index);
    }
}

void set_signal_pixel(uint8_t x, uint8_t y, bool on) {
    if (x >= 128 || y >= 48) {
        return;
    }
    // Datasheet 10.1.3 figure 10-1
    uint16_t byte_index = (y / 8) * 128 + x;
    uint8_t bit_index = y % 8;
    if (on) {
        signal_fb[byte_index] |= (1 << bit_index);
    } else {
        signal_fb[byte_index] &= ~(1 << bit_index);
    }
}

void clear_buffer() { memset(framebuffer, 0, sizeof(framebuffer)); }

void clear_signal_buffer() { memset(signal_fb, 0, sizeof(signal_fb)); }

void update_screen() {
    static const uint8_t buf[] = {
        SSD1306_CONTROL_COMMAND,
        SSD1306_SET_COLUMN_ADDRESS,
        0,
        SCREEN_W - 1,
        SSD1306_SET_PAGE_ADDRESS,
        0,
        SCREEN_H / 8 - 1,
    };
    twi_send(SSD1306_ADDR, buf, sizeof(buf));
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    twi_write(framebuffer, sizeof(framebuffer));
    twi_stop();
}

void update_signal() {
    static const uint8_t buf[] = {
        SSD1306_CONTROL_COMMAND,
        SSD1306_SET_COLUMN_ADDRESS,
        0,
        SCREEN_W - 1,
        SSD1306_SET_PAGE_ADDRESS,
        2,
        SCREEN_H / 8 - 1,
    };
    twi_send(SSD1306_ADDR, buf, sizeof(buf));

    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    twi_write(signal_fb, sizeof(signal_fb));
    twi_stop();
}

void print_text(const uint8_t page, uint8_t col, const char* text) {
    if (page > 1 || col > SCREEN_W - 6) {
        return;
    }
    const uint8_t cmd[] = {SSD1306_CONTROL_COMMAND,
                           SSD1306_SET_COLUMN_ADDRESS,
                           col,
                           SCREEN_W - 1,
                           SSD1306_SET_PAGE_ADDRESS,
                           page,
                           page};
    twi_send(SSD1306_ADDR, cmd, sizeof(cmd));
    twi_start(SSD1306_ADDR);
    twi_write_byte(SSD1306_CONTROL_DATA);
    while (*text != '\0' && col <= SCREEN_W - 6) {
        twi_write(get_glyph(*text), 5);
        twi_write_byte(0x00); // 1 empty col
        col += 6;
        text++;
    }
    // Blank the rest of the line so a longer previous text doesn't remain
    while (col < SCREEN_W) {
        twi_write_byte(0x00);
        col++;
    }
    twi_stop();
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
        utoa(sc->trigger_level, num, 10);
        break;
    case SET_TRIG_OFFSET:
        label = "TRIG OFFSET";
        utoa(sc->trigger_offset, num, 10);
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
    default:
        return;
    }
    // Label first: print_text clears to the end of the line, then the value
    // is written over the cleared part
    print_text(0, 0, label);
    print_text(0, VALUE_COL, value);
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
        if (new_offset >= 0 && new_offset <= 127) {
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
    default:
        break;
    }
    draw_setting(sc);
}

bool draw_signal_to_buffer(const scope_config_t* sc) {
    uint8_t trigger_point =
        find_trigger(sc->trigger_level, sc->trigger_offset, sc->rising_edge);
    if (trigger_point == NO_TRIGGER) {
        if (sc->trig_mode != TRIG_AUTO) {
            return false;
        }
        trigger_point = sc->trigger_offset;
    }
    clear_signal_buffer();
    const uint8_t start_index = trigger_point - sc->trigger_offset;
    uint8_t prev_y = 0;
    for (uint8_t i = 0; i < 128; i++) {
        uint8_t value = results[i + start_index];
        uint8_t y = 47 - (value * 47 / 255);
        if (i == 0) {
            prev_y = y;
        }
        // Draw a vertical line between the previous point and the
        // current point
        uint8_t y_min = (y < prev_y) ? y : prev_y;
        uint8_t y_max = (y > prev_y) ? y : prev_y;
        for (uint8_t j = y_min; j <= y_max; j++) {
            set_signal_pixel(i, j, true);
        }
        prev_y = y;
    }
    // Dotted vertical line at the trigger offset
    for (uint8_t y = 0; y < 48; y += 2) {
        set_signal_pixel(sc->trigger_offset, y, true);
    }
    // Dotted horizontal line at the trigger level, scaled like the waveform
    const uint8_t level_y = 47 - (sc->trigger_level * 47 / 255);
    for (uint8_t x = 0; x < 128; x += 2) {
        set_signal_pixel(x, level_y, true);
    }
    return true;
}

uint32_t measure_freq(uint8_t level) {
    const uint8_t hysteresis = 5;
    bool armed = false;
    uint8_t count = 0, first = 0, last = 0;
    for (uint8_t i = 0; i < 255; i++) {
        if (results[i] <= level - hysteresis)
            armed = true;
        else if (armed && results[i] > level + hysteresis) {
            armed = false;
            if (count == 0)
                first = i;
            last = i;
            count++;
        }
    }
    if (count < 2)
        return 0; // less than one full period visible
    // (count-1) periods took (last-first) samples, each (PER+1)/F_CPU seconds
    uint32_t ticks = (uint32_t)(last - first) * (TCA0.SINGLE.PER + 1);
    return F_CPU * (count - 1) / ticks;
}

// Peak-to-peak voltage in hundredths of a volt (0..VDD_CV)
uint16_t measure_vpp_cv(void) {
    uint8_t min = 255, max = 0;
    for (uint8_t i = 0; i < 255; i++) {
        uint8_t v = results[i]; // Read the volatile buffer once
        if (v < min)
            min = v;
        if (v > max)
            max = v;
    }
    return (uint32_t)(max - min) * VDD_CV / 255;
}

// Writes "X.YY Vpp"; out needs 9 chars
void format_vpp(uint16_t cv, char* out) {
    out[0] = '0' + cv / 100;
    out[1] = '.';
    out[2] = '0' + cv / 10 % 10;
    out[3] = '0' + cv % 10;
    memcpy(out + 4, " Vpp", 5); // 5 = includes the '\0'
}

void draw_stats(const scope_config_t* sc) {
    // Last shown values; start with an impossible frequency so the first
    // call always draws
    static uint32_t last_freq = UINT32_MAX;
    static uint16_t last_vpp = 0;

    const uint32_t freq = measure_freq(sc->trigger_level);
    const uint16_t vpp = measure_vpp_cv();
    if (freq == last_freq && vpp == last_vpp) {
        return; // Nothing changed, skip the TWI transfer
    }
    last_freq = freq;
    last_vpp = vpp;

    // Build the whole line first so it is sent with one print_text
    char line[22]; // 21 chars fit on a line + '\0'
    ultoa(freq, line, 10);
    uint8_t n = strlen(line);
    memcpy(line + n, " Hz", 3);
    n += 3;
    while (n < 10) { // Vpp starts at char 10 (col 60)
        line[n++] = ' ';
    }
    format_vpp(vpp, line + n); // Also writes the '\0'
    print_text(1, 0, line);
}

int main() {
    init_clock();
    init_gpio();
    twi_init(TWI_BAUD(F_CPU, TWI_SCL_HZ));
    init_screen();
    init_adc();
    init_TCA0();
    init_EVSYS();
    init_test_signal();
    sei();
    clear_buffer();
    update_screen();

    scope_config_t config = {.current = SET_X_SCALE,
                             .x_scale_index = 1,
                             .trigger_level = 128,
                             .trigger_offset = 63,
                             .rising_edge = true,
                             .trig_mode = TRIG_AUTO,
                             .stopped = false};

    set_horizontal_scale(x_scale_ms[config.x_scale_index]);

    uint8_t prev_buttons = BTN_ALL; // All released
    draw_setting(&config);
    while (true) {
        uint8_t buttons = PORTD.IN & BTN_ALL;
        if (buttons != prev_buttons) {
            uint8_t pressed = prev_buttons & ~buttons; // High to low
            prev_buttons = buttons;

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
                update_signal();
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
