/**
 * The scope's settings and the menu on the top text line that shows and
 * changes them: one setting at a time, left button selects the next one,
 * right and middle buttons step its value up and down.
 */

#ifndef MENU_H
#define MENU_H

#include <stdbool.h>
#include <stdint.h>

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
    setting_t current; // Setting shown in the menu
    uint8_t x_scale_index;
    uint8_t trigger_level;
    int8_t trigger_offset; // Trigger column relative to screen centre
    bool rising_edge;
    trig_mode_t trig_mode;
    bool stopped;
    bool test_sig_on;
} scope_config_t;

// Applies the starting settings to the sampler and draws the menu
void menu_init(const scope_config_t* sc);

// Draws the current setting and its value on the top text line
void menu_draw(const scope_config_t* sc);

// Steps the current setting's value; dir is +1 or -1
// Returns true if something changed
bool menu_adjust(scope_config_t* sc, int8_t dir);

// Moves to the next setting
void menu_next(scope_config_t* sc);

// Acts on pressed buttons (BTN_* bits from buttons_pressed()): left selects
// the next setting, right steps its value up and middle steps it down
// Returns true when menu needs updating
bool menu_handle_buttons(scope_config_t* sc, uint8_t pressed);

// Writes an ADC reading as "X.YY" volts and the '\0'; out needs 5 chars
void format_volts(uint8_t counts, char* out);

#endif
