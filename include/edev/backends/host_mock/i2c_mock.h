#ifndef EDEV_I2C_MOCK_H
#define EDEV_I2C_MOCK_H

#include "edev/bus/bus_i2c.h"

#define MOCK_LOG_MAX   64
#define MOCK_BYTES_MAX 1100
#define MOCK_REGS      256

typedef struct {
    uint8_t addr;
    size_t  len;
    bool    nostop;
    uint8_t data[MOCK_BYTES_MAX];
} mock_write_t;

typedef struct {
    mock_write_t log[MOCK_LOG_MAX];   /* every write, in order */
    int          n_writes;
    uint8_t      regs[MOCK_REGS];     /* fake register file (for register-style chips) */
    uint8_t      reg_ptr;             /* last register number written */
    bool         fail_next;           /* make the next transfer return NACK */
} i2c_mock_t;

/* ctx must outlive the bus. */
void i2c_mock_init(edev_i2c_bus_t *bus, i2c_mock_t *ctx);

#endif