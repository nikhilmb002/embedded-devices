#ifndef EDEV_FLASH_SIM_H
#define EDEV_FLASH_SIM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/bus/bus_spi.h"

#define FLASH_SIM_CAPACITY (4u * 1024u * 1024u)

typedef struct {
    uint8_t  mem[FLASH_SIM_CAPACITY];
    uint8_t  status1;
    uint8_t  status2;
    uint8_t  status3;
    bool     powered_down;
    bool     wel;
    int      busy_polls;
    uint64_t unique_id;

    /* transaction state */
    bool     cs_active;
    bool     dirty;
    uint8_t  cmd;
    int      phase;          /* 0=cmd, 1=address, 2=data */
    int      addr_bytes;
    uint32_t addr;
    uint32_t read_ptr;
    int      id_idx;
    bool     fail_next;
} flash_sim_t;

/* ctx must outlive the bus. */
void flash_sim_init(edev_spi_bus_t *bus, flash_sim_t *ctx);

#endif /* EDEV_FLASH_SIM_H */