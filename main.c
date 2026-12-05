/**
 * TWI screen: PA2, PA3
 * Signal input: PD0
 * Test signal output: PC0 (1 kHz square wave)
 * Buttons: PD7 (left), PD6 (middle), PD5 (right)
 */

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/xmega.h>
#include <string.h>
#define F_CPU 20000000UL // Set by init_clock(); needs VDD >= 4.5 V
#include <util/delay.h>

#include "ssd1306.h"

#define TWI_SCL_HZ 400000UL

#define SCREEN_W 128
#define SCREEN_H 64

// Buttons on PORTD, active low
#define BTN_LEFT PIN7_bm
#define BTN_MIDDLE PIN6_bm
#define BTN_RIGHT PIN5_bm
#define BTN_ALL (BTN_LEFT | BTN_MIDDLE | BTN_RIGHT)

static uint8_t framebuffer[1024] = {0}; // Whole screen
static uint8_t signal_fb[768] = {0};    // pages 1-6 for signal?
volatile uint8_t results[256] = {0};
volatile uint8_t results_index = 0;
volatile uint8_t samples_taken = 0;

void set_pixel(uint8_t x, uint8_t y, uint8_t on);
void twi_send(const uint8_t addr, const uint8_t* data, uint16_t count);

ISR(ADC0_RESRDY_vect) {
    ADC0.INTFLAGS = ADC_RESRDY_bm;     // Clear the interrupt flag
    results[results_index] = ADC0.RES; // Read the ADC result
    results_index++;
    if (results_index >= 255) {
        samples_taken = 1;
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

uint8_t find_rising_trigger(const uint8_t trigger_level, const uint8_t offset) {
    uint8_t under_threshold = 0;
    const uint8_t hysteresis = 5;
    for (uint8_t i = offset; i < sizeof(results) - (128 - offset); i++) {
        if (results[i] <= trigger_level - hysteresis) {
            under_threshold = 1;
        } else if (under_threshold && results[i] > trigger_level + hysteresis) {
            return i;
        }
    }
    return offset;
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

void twi_init() {
    // TWI0_CTRLA = TWI_SDAHOLD_500NS_gc; // ?
    // f_SCL = F_CPU / (10 + 2 * MBAUD), ignoring rise time
    TWI0.MBAUD = (F_CPU / TWI_SCL_HZ - 10) / 2;

    TWI0_MCTRLA = TWI_ENABLE_bm;
    TWI0.MSTATUS = TWI_BUSSTATE_IDLE_gc;
}

// 3C and 3D
void twi_send(const uint8_t addr, const uint8_t* data, uint16_t count) {
    TWI0_MADDR = addr << 1;

    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }

    for (uint16_t i = 0; i < count; i++) {
        TWI0_MDATA = data[i];
        while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
        }
    }
    TWI0_MCTRLB |= TWI_MCMD_STOP_gc;
}

void set_pixel(uint8_t x, uint8_t y, uint8_t on) {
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

void set_signal_pixel(uint8_t x, uint8_t y, uint8_t on) {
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
    TWI0_MADDR = SSD1306_ADDR << 1;

    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }

    TWI0_MDATA = SSD1306_CONTROL_DATA;
    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }

    for (uint16_t i = 0; i < sizeof(framebuffer); i++) {
        TWI0_MDATA = framebuffer[i];
        while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
        }
    }
    TWI0_MCTRLB |= TWI_MCMD_STOP_gc;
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

    TWI0_MADDR = SSD1306_ADDR << 1;
    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }
    TWI0_MDATA = SSD1306_CONTROL_DATA;
    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }
    for (uint16_t i = 0; i < sizeof(signal_fb); i++) {
        TWI0_MDATA = signal_fb[i];
        while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
        }
    }
    TWI0_MCTRLB |= TWI_MCMD_STOP_gc;
}

// Classic 5x7 font. One byte per column, LSB = top row (same layout as the
// SSD1306 pages, so a glyph can be copied straight into the framebuffer).
static const char char_map[] = "0123456789 uksHzVp";
static const uint8_t chars[][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9
    {0x00, 0x00, 0x00, 0x00, 0x00}, // (space)
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // u
    {0x7F, 0x10, 0x28, 0x44, 0x00}, // k
    {0x48, 0x54, 0x54, 0x54, 0x20}, // s
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // H
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // z
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // V
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // p
};

int main() {
    init_clock();
    init_gpio();
    twi_init();
    init_screen();
    init_adc();
    init_TCA0();
    init_EVSYS();
    init_test_signal();
    sei();
    clear_buffer();
    update_screen();

    const uint8_t trigger_offset = 32;
    const uint8_t trigger_level = 128;

    const uint8_t x_scale_ms[] = {1, 2, 5, 10, 20, 50, 100, 200};
    uint8_t x_scale_index = 0;
    set_horizontal_scale(x_scale_ms[x_scale_index]);

    uint8_t prev_buttons = BTN_ALL; // All released

    while (1) {
        uint8_t buttons = PORTD.IN & BTN_ALL;
        if (buttons != prev_buttons) {
            uint8_t pressed = prev_buttons & ~buttons; // High to low
            prev_buttons = buttons;

            if ((pressed & BTN_RIGHT) &&
                x_scale_index < sizeof(x_scale_ms) - 1) {
                x_scale_index++;
                set_horizontal_scale(x_scale_ms[x_scale_index]);
            }
            if ((pressed & BTN_MIDDLE) && x_scale_index > 0) {
                x_scale_index--;
                set_horizontal_scale(x_scale_ms[x_scale_index]);
            }
            _delay_ms(20); // Debounce: ignore contact bounce
        }

        if (samples_taken) {
            samples_taken = 0;
            // clear_buffer();
            clear_signal_buffer();
            const uint8_t trigger_point =
                find_rising_trigger(trigger_level, trigger_offset);
            const uint8_t start_index = trigger_point - trigger_offset;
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
                    set_signal_pixel(i, j, 1);
                }
                prev_y = y;
            }
            update_signal();
            TCA0.SINGLE.CTRLA |= TCA_SINGLE_ENABLE_bm;
        }
    }

    return 0;
}
