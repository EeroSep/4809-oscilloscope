/**
 * Draws a capture: the trace with trigger markers in the graphics area, and
 * the frequency and peak-to-peak voltage on the second text line.
 */

#ifndef WAVEFORM_H
#define WAVEFORM_H

#include <stdbool.h>

#include "menu.h"

// Draws the trace into the display's graphics buffer, lined up on the
// trigger point; send it with display_flush(). Returns false, drawing
// nothing, when there is no trigger and the mode is not AUTO.
bool waveform_draw(const scope_config_t* sc);

// Draws the frequency and Vpp line; skips the transfer if unchanged
void waveform_draw_stats(const scope_config_t* sc);

#endif
