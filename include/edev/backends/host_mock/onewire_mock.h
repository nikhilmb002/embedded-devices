#ifndef EDEV_ONEWIRE_MOCK_H
#define EDEV_ONEWIRE_MOCK_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "edev/bus/bus_onewire.h"

#define ONEWIRE_MOCK_MAX_BITS 4096

typedef struct {
    bool     present;                       /* response to reset/presence */
    bool     fail_next;                     /* next operation returns EDEV_ERR_IO */
    int      n_resets;
    int      n_writes;
    int      n_reads;
    bool     write_log[ONEWIRE_MOCK_MAX_BITS];
    size_t   write_len;
    bool     read_bits[ONEWIRE_MOCK_MAX_BITS];
    size_t   read_len;
    size_t   read_pos;
    bool     pullup;
    int      n_pullups;
} onewire_mock_t;

/* ctx must outlive the bus. */
void onewire_mock_init(edev_onewire_bus_t *bus, onewire_mock_t *ctx);

#endif /* EDEV_ONEWIRE_MOCK_H */
