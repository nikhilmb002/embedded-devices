#include "edev/backends/host_mock/ds18b20_sim.h"
#include "edev/bus/onewire_dev.h"
#include "edev/drivers/sensor/ds18b20_regs.h"
#include <string.h>

static void update_scratch(ds18b20_sim_dev_t *dev) {
    uint16_t raw = (uint16_t)dev->temp_raw;
    dev->scratch[DS18B20_SCRATCH_TEMP_LSB] = (uint8_t)(raw & 0xFF);
    dev->scratch[DS18B20_SCRATCH_TEMP_MSB] = (uint8_t)(raw >> 8);
    dev->scratch[DS18B20_SCRATCH_TH] = dev->th;
    dev->scratch[DS18B20_SCRATCH_TL] = dev->tl;
    dev->scratch[DS18B20_SCRATCH_CONFIG] = dev->config;
    dev->scratch[5] = 0xFF;
    dev->scratch[6] = 0xFF;
    dev->scratch[7] = 0xFF;

    uint8_t crc = edev_onewire_crc8(dev->scratch, DS18B20_SCRATCHPAD_LEN - 1);
    if (dev->bad_crc) crc ^= 0xFF;
    dev->scratch[DS18B20_SCRATCH_CRC] = crc;
}

static void queue_bit(ds18b20_sim_t *s, bool bit) {
    if (s->out_len < (int)(sizeof s->out_bits / sizeof s->out_bits[0]))
        s->out_bits[s->out_len++] = bit;
}

static void queue_byte(ds18b20_sim_t *s, uint8_t value) {
    for (int bit = 0; bit < 8; bit++)
        queue_bit(s, ((value >> bit) & 1u) != 0);
}

static void queue_bytes(ds18b20_sim_t *s, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) queue_byte(s, data[i]);
}

static int find_rom(ds18b20_sim_t *s, const uint8_t rom[8]) {
    for (int i = 0; i < s->n_devices; i++)
        if (memcmp(s->dev[i].rom, rom, 8) == 0) return i;
    return -1;
}

static void start_search(ds18b20_sim_t *s) {
    for (int i = 0; i < DS18B20_SIM_MAX_DEVICES; i++)
        s->search_candidate[i] = (i < s->n_devices);
    s->search_bit = 0;
    s->search_read_phase = 0;
    s->search_id_bit = true;
    s->search_cmp_bit = true;
    s->search_found = -1;
    s->state = DS18B20_SIM_SEARCH;
}

static void process_byte(ds18b20_sim_t *s, uint8_t b) {
    switch (s->state) {
        case DS18B20_SIM_ROM_CMD:
            switch (b) {
                case DS18B20_CMD_READ_ROM:
                    if (s->n_devices > 0) {
                        queue_bytes(s, s->dev[0].rom, 8);
                        s->selected = 0;
                    }
                    s->state = DS18B20_SIM_IDLE;
                    break;

                case DS18B20_CMD_SKIP_ROM:
                    s->selected = (s->n_devices == 1) ? 0 : -1;
                    s->state = DS18B20_SIM_FUNC_CMD;
                    break;

                case DS18B20_CMD_MATCH_ROM:
                    memset(s->match_rom, 0, sizeof s->match_rom);
                    s->match_bytes = 0;
                    s->state = DS18B20_SIM_MATCH_ROM;
                    break;

                case DS18B20_CMD_SEARCH_ROM:
                    start_search(s);
                    break;

                default:
                    s->state = DS18B20_SIM_IDLE;
                    break;
            }
            break;

        case DS18B20_SIM_MATCH_ROM:
            s->match_rom[s->match_bytes++] = b;
            if (s->match_bytes == 8) {
                s->selected = find_rom(s, s->match_rom);
                s->state = DS18B20_SIM_FUNC_CMD;
            }
            break;

        case DS18B20_SIM_FUNC_CMD:
            switch (b) {
                case DS18B20_CMD_CONVERT_T:
                    for (int i = 0; i < s->n_devices; i++) {
                        if (s->selected >= 0 && i != s->selected) continue;
                        s->dev[i].conversion_pending = true;
                        update_scratch(&s->dev[i]);
                    }
                    s->conversion_polls = 2;
                    s->state = DS18B20_SIM_CONVERTING;
                    break;

                case DS18B20_CMD_READ_SCRATCH: {
                    int index = (s->selected >= 0) ? s->selected : 0;
                    if (s->n_devices > 0) {
                        update_scratch(&s->dev[index]);
                        queue_bytes(s, s->dev[index].scratch,
                                    DS18B20_SCRATCHPAD_LEN);
                    }
                    s->state = DS18B20_SIM_IDLE;
                    break;
                }

                case DS18B20_CMD_WRITE_SCRATCH:
                    s->write_bytes = 0;
                    s->state = DS18B20_SIM_WRITE_SCRATCH;
                    break;

                case DS18B20_CMD_COPY_SCRATCH:
                    for (int i = 0; i < s->n_devices; i++) {
                        if (s->selected >= 0 && i != s->selected) continue;
                        s->dev[i].eeprom_th = s->dev[i].th;
                        s->dev[i].eeprom_tl = s->dev[i].tl;
                        s->dev[i].eeprom_config = s->dev[i].config;
                    }
                    s->state = DS18B20_SIM_IDLE;
                    break;

                case DS18B20_CMD_RECALL_E2:
                    for (int i = 0; i < s->n_devices; i++) {
                        if (s->selected >= 0 && i != s->selected) continue;
                        s->dev[i].th = s->dev[i].eeprom_th;
                        s->dev[i].tl = s->dev[i].eeprom_tl;
                        s->dev[i].config = s->dev[i].eeprom_config;
                        update_scratch(&s->dev[i]);
                    }
                    s->state = DS18B20_SIM_IDLE;
                    break;

                case DS18B20_CMD_READ_POWER: {
                    int index = (s->selected >= 0) ? s->selected : 0;
                    bool external = (s->n_devices > 0) &&
                                    !s->dev[index].parasite;
                    queue_bit(s, external);
                    s->state = DS18B20_SIM_IDLE;
                    break;
                }

                default:
                    s->state = DS18B20_SIM_IDLE;
                    break;
            }
            break;

        case DS18B20_SIM_WRITE_SCRATCH:
            s->write_buf[s->write_bytes++] = b;
            if (s->write_bytes == 3) {
                for (int i = 0; i < s->n_devices; i++) {
                    if (s->selected >= 0 && i != s->selected) continue;
                    s->dev[i].th = s->write_buf[0];
                    s->dev[i].tl = s->write_buf[1];
                    s->dev[i].config = s->write_buf[2];
                    update_scratch(&s->dev[i]);
                }
                s->write_bytes = 0;
                s->state = DS18B20_SIM_IDLE;
            }
            break;

        default:
            break;
    }
}

static int sim_reset(edev_onewire_bus_t *bus, bool *present) {
    ds18b20_sim_t *s = bus->ctx;

    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }

    s->n_resets++;
    s->state = DS18B20_SIM_ROM_CMD;
    s->in_byte = 0;
    s->in_bits = 0;
    s->match_bytes = 0;
    s->write_bytes = 0;
    s->selected = -1;
    s->out_len = 0;
    s->out_pos = 0;
    s->search_bit = 0;
    s->search_read_phase = 0;
    s->search_found = -1;

    for (int i = 0; i < s->n_devices; i++)
        s->dev[i].conversion_pending = false;

    *present = s->n_devices > 0;
    return EDEV_OK;
}

static int sim_write_bit(edev_onewire_bus_t *bus, bool bit) {
    ds18b20_sim_t *s = bus->ctx;

    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }

    if (s->state == DS18B20_SIM_IDLE || s->state == DS18B20_SIM_CONVERTING)
        return EDEV_OK;

    if (s->state == DS18B20_SIM_SEARCH) {
        if (s->search_read_phase != 2) return EDEV_OK;

        bool any = false;
        for (int i = 0; i < s->n_devices; i++) {
            if (!s->search_candidate[i]) continue;
            bool device_bit =
                ((s->dev[i].rom[s->search_bit / 8] >>
                  (s->search_bit % 8)) & 1u) != 0;
            if (device_bit == bit) any = true;
            else s->search_candidate[i] = false;
        }

        if (!any) {
            s->state = DS18B20_SIM_IDLE;
            s->search_found = -1;
            return EDEV_OK;
        }

        s->search_bit++;
        if (s->search_bit >= 64) {
            for (int i = 0; i < s->n_devices; i++) {
                if (s->search_candidate[i]) {
                    s->search_found = i;
                    break;
                }
            }
            s->selected = s->search_found;
            s->state = DS18B20_SIM_ROM_CMD;
        } else {
            s->search_read_phase = 0;
        }
        return EDEV_OK;
    }

    s->in_byte |= (uint8_t)((bit ? 1u : 0u) << s->in_bits);
    s->in_bits++;
    if (s->in_bits == 8) {
        uint8_t value = s->in_byte;
        s->in_byte = 0;
        s->in_bits = 0;
        process_byte(s, value);
    }
    return EDEV_OK;
}

static int sim_read_bit(edev_onewire_bus_t *bus, bool *bit) {
    ds18b20_sim_t *s = bus->ctx;

    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }

    if (s->out_pos < s->out_len) {
        *bit = s->out_bits[s->out_pos++];
        return EDEV_OK;
    }

    if (s->state == DS18B20_SIM_SEARCH) {
        if (s->search_read_phase == 0) {
            bool any0 = false;
            bool any1 = false;
            for (int i = 0; i < s->n_devices; i++) {
                if (!s->search_candidate[i]) continue;
                bool device_bit =
                    ((s->dev[i].rom[s->search_bit / 8] >>
                      (s->search_bit % 8)) & 1u) != 0;
                if (device_bit) any1 = true;
                else            any0 = true;
            }
            s->search_id_bit  = !any0;
            s->search_cmp_bit = !any1;
            *bit = s->search_id_bit;
            s->search_read_phase = 1;
        } else if (s->search_read_phase == 1) {
            *bit = s->search_cmp_bit;
            s->search_read_phase = 2;
        } else {
            *bit = true;
        }
        return EDEV_OK;
    }

    if (s->state == DS18B20_SIM_CONVERTING) {
        if (s->conversion_polls > 0) {
            s->conversion_polls--;
            *bit = false;
        } else {
            for (int i = 0; i < s->n_devices; i++)
                s->dev[i].conversion_pending = false;
            s->state = DS18B20_SIM_ROM_CMD;
            *bit = true;
        }
        return EDEV_OK;
    }

    *bit = true;
    return EDEV_OK;
}

static int sim_set_pullup(edev_onewire_bus_t *bus, bool on) {
    ds18b20_sim_t *s = bus->ctx;

    if (s->fail_next) { s->fail_next = false; return EDEV_ERR_IO; }

    s->pullup = on;
    s->n_pullups++;
    return EDEV_OK;
}

static const edev_onewire_ops_t sim_ops = {
    .reset      = sim_reset,
    .write_bit  = sim_write_bit,
    .read_bit   = sim_read_bit,
    .set_pullup = sim_set_pullup,
};

void ds18b20_sim_init(edev_onewire_bus_t *bus, ds18b20_sim_t *ctx) {
    memset(ctx, 0, sizeof *ctx);
    bus->ops = &sim_ops;
    bus->ctx = ctx;
}

int ds18b20_sim_add(ds18b20_sim_t *ctx, const uint8_t rom[8], int16_t temp_raw) {
    if (!ctx || !rom) return EDEV_ERR_INVAL;
    if (ctx->n_devices >= DS18B20_SIM_MAX_DEVICES) return EDEV_ERR_INVAL;

    int index = ctx->n_devices++;
    ds18b20_sim_dev_t *dev = &ctx->dev[index];

    memset(dev, 0, sizeof *dev);
    memcpy(dev->rom, rom, sizeof dev->rom);
    dev->temp_raw = temp_raw;
    dev->th = 0x4B;
    dev->tl = 0x46;
    dev->config = DS18B20_CONFIG_DEFAULT;
    dev->eeprom_th = dev->th;
    dev->eeprom_tl = dev->tl;
    dev->eeprom_config = dev->config;
    update_scratch(dev);
    return index;
}

void ds18b20_sim_set_temp(ds18b20_sim_t *ctx, int index, int16_t temp_raw) {
    if (!ctx || index < 0 || index >= ctx->n_devices) return;

    ctx->dev[index].temp_raw = temp_raw;
    update_scratch(&ctx->dev[index]);
}
