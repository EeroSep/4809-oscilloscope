#include "twi.h"

#include <avr/io.h>

void twi_init(uint8_t baud) {
    TWI0_MCTRLA = 0; // MBAUD may only be written while the master is off
    TWI0.MBAUD = baud;

    TWI0_MCTRLA = TWI_ENABLE_bm;
    TWI0.MSTATUS = TWI_BUSSTATE_IDLE_gc;
}

static void twi_wait(void) {
    while ((TWI0_MSTATUS & TWI_WIF_bm) == 0) {
    }
}

void twi_start(uint8_t addr) {
    TWI0_MADDR = addr << 1;
    twi_wait();
}

void twi_write_byte(uint8_t byte) {
    TWI0_MDATA = byte;
    twi_wait();
}

void twi_write(const uint8_t* data, uint16_t count) {
    for (uint16_t i = 0; i < count; i++) {
        twi_write_byte(data[i]);
    }
}

void twi_stop(void) { TWI0_MCTRLB |= TWI_MCMD_STOP_gc; }

void twi_send(uint8_t addr, const uint8_t* data, uint16_t count) {
    twi_start(addr);
    twi_write(data, count);
    twi_stop();
}
