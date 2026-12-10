#include "menu.h"

#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "buttons.h"
#include "display.h"
#include "sampler.h"
#include "test_signal.h"

#define VALUE_COL 72 // 12 chars in, after the longest label

static const uint8_t x_scale_ms[] = {1, 2, 5, 10, 20, 50, 100, 200};

void menu_init(const scope_config_t* sc) {
    sampler_set_scale(x_scale_ms[sc->x_scale_index]);
    menu_draw(sc);
}

void format_volts(uint8_t counts, char* out) {
    uint16_t cv = (uint32_t)counts * VDD_CENTIVOLTS / 255;
    out[0] = '0' + cv / 100;
    out[1] = '.';
    out[2] = '0' + cv / 10 % 10;
    out[3] = '0' + cv % 10;
    out[4] = '\0';
}

void menu_draw(const scope_config_t* sc) {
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

bool menu_adjust(scope_config_t* sc, int8_t dir) {
    switch (sc->current) {
    case SET_X_SCALE: {
        int8_t new_scale = sc->x_scale_index + dir;
        if (new_scale >= 0 && new_scale < (int8_t)sizeof(x_scale_ms)) {
            sc->x_scale_index = new_scale;
            sampler_set_scale(x_scale_ms[new_scale]);
            return true;
        }
        return false;
    }
    case SET_TRIG_LEVEL: {
        int16_t new_trig = sc->trigger_level + 4 * dir;
        if (new_trig >= 5 && new_trig <= 250) {
            sc->trigger_level = new_trig;
            return true;
        }
        return false;
    }
    case SET_TRIG_OFFSET: {
        // Trigger point must stay inside the 128 px window
        int16_t new_offset = sc->trigger_offset + 2 * dir;
        if (new_offset >= -SCREEN_W / 2 && new_offset <= SCREEN_W / 2 - 1) {
            sc->trigger_offset = new_offset;
            return true;
        }
        return false;
    }
    case SET_TRIG_EDGE:
        sc->rising_edge = !sc->rising_edge;
        return true;
    case SET_TRIG_MODE:
        sc->trig_mode = (sc->trig_mode + 3 + dir) % 3;
        return true;
    case SET_STOP:
        sc->stopped = !sc->stopped;
        if (!sc->stopped) {
            sampler_start();
        }
        return true;
    case SET_TEST_SIG:
        sc->test_sig_on = !sc->test_sig_on;
        test_signal_set(sc->test_sig_on);
        return true;
    default:
        return false;
    }
}

void menu_next(scope_config_t* sc) {
    sc->current = (sc->current + 1) % SET_COUNT;
}

bool menu_handle_buttons(scope_config_t* sc, uint8_t pressed) {
    if (pressed & BTN_RIGHT) {
        return menu_adjust(sc, +1);
    }
    if (pressed & BTN_MIDDLE) {
        return menu_adjust(sc, -1);
    }
    if (pressed & BTN_LEFT) {
        menu_next(sc);
        return true;
    }
    return false;
}
