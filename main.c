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

#include "board.h"
#include <util/delay.h> // After board.h, which defines F_CPU

#include "buttons.h"
#include "display.h"
#include "logo.h"
#include "menu.h"
#include "power.h"
#include "sampler.h"
#include "test_signal.h"
#include "twi.h"
#include "waveform.h"

#define TWI_SCL_HZ 400000UL
#define LOGO_MS 2000 // How long the startup logo is shown

void init_clock() {
    // Run from the 20 MHz oscillator undivided (the default divides by 6)
    _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, 0);
}

void set_vertical_scale() {}

// Sleeps until an interrupt, unless there is already work to do
static void sleep_until_work(void) {
    // No interrupt may slip in between the check and the sleep
    asm volatile("cli" ::: "memory");
    if (!sampler_has_capture() && !buttons_pending()) {
        power_sleep();
    }
    asm volatile("sei" ::: "memory");
}

int main() {
    init_clock();
    buttons_init();
    twi_init(TWI_BAUD(F_CPU, TWI_SCL_HZ));
    display_init();
    display_draw_image(display_image);
    _delay_ms(LOGO_MS);
    display_clear();
    sampler_init();
    test_signal_init();
    power_init();
    asm volatile("sei" ::: "memory");

    scope_config_t config = {.current = SET_X_SCALE,
                             .x_scale_index = 1,
                             .trigger_level = 128,
                             .trigger_offset = 0,
                             .rising_edge = true,
                             .trig_mode = TRIG_AUTO,
                             .stopped = false,
                             .test_sig_on = true};
    menu_init(&config);

    while (true) {
        sleep_until_work();
        power_update();

        uint8_t pressed = buttons_pressed();
        if (pressed && power_wake()) {
            pressed = 0; // The first press only brightens the screen
        }
        menu_handle_buttons(&config, pressed);

        if (sampler_take_capture()) {
            if (waveform_draw(&config)) {
                display_flush();
                waveform_draw_stats(&config);
                if (config.trig_mode == TRIG_SINGLE) {
                    config.stopped = true; // Freeze after trigger captured
                    config.current = SET_STOP;
                    menu_draw(&config);
                }
            }
            if (!config.stopped) {
                sampler_start();
            }
        }
    }

    return 0;
}
