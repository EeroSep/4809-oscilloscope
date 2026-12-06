/**
 * Settings shared by every module. Include this before <util/delay.h>.
 */

#ifndef BOARD_H
#define BOARD_H

#define F_CPU 20000000UL // Set by init_clock(); needs VDD >= 4.5 V

#define VDD_CENTIVOLTS 500 // ADC reference (VDD); measure it

#endif
