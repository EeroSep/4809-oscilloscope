#ifndef TWI_H
#define TWI_H

#include <stdint.h>

// MBAUD value for an SCL frequency: f_SCL = f_CPU / (10 + 2 * MBAUD),
// ignoring rise time
#define TWI_BAUD(f_cpu, f_scl) (((f_cpu) / (f_scl) - 10) / 2)

// Sets up the master at the given MBAUD. Can be called again to change the
// speed between transactions.
void twi_init(uint8_t baud);

// One transaction is twi_start, any number of writes, then twi_stop
void twi_start(uint8_t addr);
void twi_write_byte(uint8_t byte);
void twi_write(const uint8_t* data, uint16_t count);
void twi_stop(void);

// A whole transaction in one call
void twi_send(uint8_t addr, const uint8_t* data, uint16_t count);

#endif
