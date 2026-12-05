/**
 * SSD1306 OLED controller commands.
 *
 * Names follow the "Command" column of the datasheet's Table 9-1, in upper
 * snake case with an SSD1306_ prefix. Section numbers point to the command's
 * description in chapter 10.
 *
 * - Commands that pick a variant with their low bits (AEh/AFh, A6h/A7h...)
 *   get one name per variant, worded as in the table's description column.
 * - Commands that carry a value in their low bits (40h~7Fh...) are defined
 *   as the base opcode; OR the value into it.
 * - Multi-byte commands are defined as the opcode only; the argument bytes
 *   follow it. Arguments that pick from a fixed set of options are defined
 *   too, named <COMMAND>_<OPTION>.
 */

#ifndef SSD1306_H
#define SSD1306_H

#define SSD1306_ADDR 0x3C

// Control byte sent after the I2C address (8.1.5.2): Co = 0, D/C# selects
// whether the bytes that follow are commands or display data
#define SSD1306_CONTROL_COMMAND 0x00
#define SSD1306_CONTROL_DATA 0x40

// Fundamental commands
#define SSD1306_SET_CONTRAST_CONTROL 0x81  // 10.1.7, + contrast 0-255
#define SSD1306_ENTIRE_DISPLAY_RESUME 0xA4 // 10.1.9, display RAM content
#define SSD1306_ENTIRE_DISPLAY_ON 0xA5     // 10.1.9, all pixels on
#define SSD1306_SET_NORMAL_DISPLAY 0xA6    // 10.1.10
#define SSD1306_SET_INVERSE_DISPLAY 0xA7   // 10.1.10
#define SSD1306_SET_DISPLAY_OFF 0xAE       // 10.1.12, sleep mode
#define SSD1306_SET_DISPLAY_ON 0xAF        // 10.1.12

// Scrolling commands
// 10.2.1, + dummy 0x00, start page, interval, end page, dummy 0x00, 0xFF
#define SSD1306_RIGHT_HORIZONTAL_SCROLL 0x26
#define SSD1306_LEFT_HORIZONTAL_SCROLL 0x27
// 10.2.2, + dummy 0x00, start page, interval, end page, vertical offset
#define SSD1306_VERTICAL_AND_RIGHT_HORIZONTAL_SCROLL 0x29
#define SSD1306_VERTICAL_AND_LEFT_HORIZONTAL_SCROLL 0x2A
#define SSD1306_DEACTIVATE_SCROLL 0x2E // 10.2.3
#define SSD1306_ACTIVATE_SCROLL 0x2F   // 10.2.4
// 10.2.5, + rows in top fixed area, rows in scroll area
#define SSD1306_SET_VERTICAL_SCROLL_AREA 0xA3

// Addressing setting commands
// Page addressing mode only: start column = lower nibble | higher nibble
#define SSD1306_SET_LOWER_COLUMN_START_ADDRESS 0x00  // 10.1.1, | column & 0x0F
#define SSD1306_SET_HIGHER_COLUMN_START_ADDRESS 0x10 // 10.1.2, | column >> 4
#define SSD1306_SET_MEMORY_ADDRESSING_MODE 0x20      // 10.1.3, + mode
#define SSD1306_SET_MEMORY_ADDRESSING_MODE_HORIZONTAL 0x00
#define SSD1306_SET_MEMORY_ADDRESSING_MODE_VERTICAL 0x01
#define SSD1306_SET_MEMORY_ADDRESSING_MODE_PAGE 0x02
#define SSD1306_SET_COLUMN_ADDRESS 0x21 // 10.1.4, + start, end (0-127)
#define SSD1306_SET_PAGE_ADDRESS 0x22   // 10.1.5, + start, end (0-7)
// 10.1.13, page addressing mode only, | page 0-7
#define SSD1306_SET_PAGE_START_ADDRESS 0xB0

// Hardware configuration commands
#define SSD1306_SET_DISPLAY_START_LINE 0x40       // 10.1.6, | line 0-63
#define SSD1306_SET_SEGMENT_REMAP_NORMAL 0xA0     // 10.1.8, column 0 -> SEG0
#define SSD1306_SET_SEGMENT_REMAP_REMAPPED 0xA1   // 10.1.8, column 127 -> SEG0
#define SSD1306_SET_MULTIPLEX_RATIO 0xA8          // 10.1.11, + rows - 1
#define SSD1306_SET_COM_OUTPUT_SCAN_NORMAL 0xC0   // 10.1.14, COM0 -> COM[N-1]
#define SSD1306_SET_COM_OUTPUT_SCAN_REMAPPED 0xC8 // 10.1.14, COM[N-1] -> COM0
#define SSD1306_SET_DISPLAY_OFFSET 0xD3 // 10.1.15, + vertical shift 0-63
#define SSD1306_SET_COM_PINS 0xDA       // 10.1.18, + configuration

// Timing and driving scheme commands
#define SSD1306_SET_DISPLAY_CLOCK_DIVIDE 0xD5 // 10.1.16, + osc freq | ratio
#define SSD1306_SET_PRECHARGE_PERIOD 0xD9     // 10.1.17, + phase 2 | phase 1
#define SSD1306_SET_VCOMH_DESELECT_LEVEL 0xDB // 10.1.19, + level
#define SSD1306_NOP 0xE3                      // 10.1.20

// Charge pump (application note, section 2.1)
#define SSD1306_CHARGE_PUMP_SETTING 0x8D // + enable/disable
#define SSD1306_CHARGE_PUMP_SETTING_DISABLE 0x10
#define SSD1306_CHARGE_PUMP_SETTING_ENABLE 0x14

#endif
