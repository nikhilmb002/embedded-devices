#include "test.h"
#include <math.h>
#include <string.h>
#include "edev/backends/host_mock/ds18b20_sim.h"
#include "edev/bus/onewire_dev.h"
#include "edev/drivers/sensor/ds18b20.h"

static edev_onewire_bus_t bus;
static ds18b20_sim_t      sim;
static ds18b20_t          sensor;

static void make_rom(uint8_t rom[8], uint8_t serial) {
    rom[0] = DS18B20_FAMILY_CODE;
    rom[1] = 0x01;
    rom[2] = 0x02;
    rom[3] = 0x03;
    rom[4] = 0x04;
    rom[5] = 0x05;
    rom[6] = serial;
    rom[7] = 0;
    rom[7] = edev_onewire_crc8(rom, 7);
}

static bool rom_equal(const uint8_t a[8], const uint8_t b[8]) {
    return memcmp(a, b, 8) == 0;
}

int main(void) {
    uint8_t rom[8];
    make_rom(rom, 0x11);

    ds18b20_sim_init(&bus, &sim);

    /* ---- argument checks and no-device presence ---- */
    CHECK(ds18b20_init(NULL, &bus, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_init(&sensor, NULL, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_init(&sensor, &bus, rom) == EDEV_ERR_NACK);

    int index = ds18b20_sim_add(&sim, rom, 0x0190);   /* +25.0 C */
    CHECK(index == 0);

    /* ---- init/probe and ROM ---- */
    CHECK(ds18b20_init(&sensor, &bus, NULL) == EDEV_OK);
    CHECK(ds18b20_is_present(&sensor) == EDEV_OK);

    uint8_t read_rom[8];
    CHECK(ds18b20_read_rom(&sensor, read_rom) == EDEV_OK);
    CHECK(rom_equal(read_rom, rom));
    CHECK(sensor.dev.rom_valid);

    CHECK(ds18b20_init(&sensor, &bus, rom) == EDEV_OK);
    CHECK(ds18b20_init(&sensor, &bus, NULL) == EDEV_OK);

    uint8_t bad_rom[8];
    make_rom(bad_rom, 0x22);
    bad_rom[7] ^= 0xFF;
    CHECK(ds18b20_init(&sensor, &bus, bad_rom) == EDEV_ERR_INVAL);

    uint8_t wrong_family[8];
    make_rom(wrong_family, 0x33);
    wrong_family[0] = 0x10;
    wrong_family[7] = edev_onewire_crc8(wrong_family, 7);
    CHECK(ds18b20_init(&sensor, &bus, wrong_family) == EDEV_ERR_INVAL);

    CHECK(ds18b20_init(&sensor, &bus, NULL) == EDEV_OK);

    /* ---- raw and converted temperature, including negative values ---- */
    int16_t raw = 0;
    CHECK(ds18b20_read_raw(&sensor, &raw) == EDEV_OK);
    CHECK(raw == 0x0190);

    float temp = 0.0f;
    CHECK(ds18b20_read_temperature(&sensor, &temp) == EDEV_OK);
    CHECK(fabsf(temp - 25.0f) < 0.0001f);

    ds18b20_sim_set_temp(&sim, 0, -161);              /* -10.0625 C */
    CHECK(ds18b20_read_temperature(&sensor, &temp) == EDEV_OK);
    CHECK(fabsf(temp + 10.0625f) < 0.0001f);

    ds18b20_sim_set_temp(&sim, 0, 0x0550);            /* power-on +85 C */
    CHECK(ds18b20_read_temperature(&sensor, &temp) == EDEV_OK);
    CHECK(fabsf(temp - 85.0f) < 0.0001f);

    ds18b20_sim_set_temp(&sim, 0, 0x0190);

    /* ---- resolution ---- */
    ds18b20_res_t res = DS18B20_RES_12BIT;
    CHECK(ds18b20_set_resolution(&sensor, DS18B20_RES_9BIT) == EDEV_OK);
    CHECK(ds18b20_get_resolution(&sensor, &res) == EDEV_OK);
    CHECK(res == DS18B20_RES_9BIT);
    CHECK((sim.dev[0].config & DS18B20_CONFIG_RES_MASK) ==
          DS18B20_CONFIG_RES_9BIT);

    CHECK(ds18b20_set_resolution(&sensor, DS18B20_RES_12BIT) == EDEV_OK);
    CHECK(ds18b20_get_resolution(&sensor, &res) == EDEV_OK);
    CHECK(res == DS18B20_RES_12BIT);
    CHECK(ds18b20_set_resolution(&sensor, (ds18b20_res_t)99) == EDEV_ERR_INVAL);

    /* ---- alarm thresholds ---- */
    CHECK(ds18b20_set_alarm(&sensor, 30, 20) == EDEV_OK);
    bool alarm = true;
    CHECK(ds18b20_alarm(&sensor, &alarm) == EDEV_OK);
    CHECK(!alarm);

    ds18b20_sim_set_temp(&sim, 0, 35 * DS18B20_RAW_PER_C);
    CHECK(ds18b20_alarm(&sensor, &alarm) == EDEV_OK);
    CHECK(alarm);

    ds18b20_sim_set_temp(&sim, 0, 15 * DS18B20_RAW_PER_C);
    CHECK(ds18b20_alarm(&sensor, &alarm) == EDEV_OK);
    CHECK(alarm);

    ds18b20_sim_set_temp(&sim, 0, 0x0190);

    /* ---- EEPROM copy and recall ---- */
    CHECK(ds18b20_set_resolution(&sensor, DS18B20_RES_11BIT) == EDEV_OK);
    CHECK(ds18b20_set_alarm(&sensor, 40, 10) == EDEV_OK);
    CHECK(ds18b20_copy_scratchpad(&sensor) == EDEV_OK);
    CHECK((sim.dev[0].eeprom_config & DS18B20_CONFIG_RES_MASK) ==
          DS18B20_CONFIG_RES_11BIT);
    CHECK(sim.dev[0].eeprom_th == 40);
    CHECK(sim.dev[0].eeprom_tl == 10);

    sim.dev[0].config = DS18B20_CONFIG_DEFAULT;
    sim.dev[0].th = 0x4B;
    sim.dev[0].tl = 0x46;
    CHECK(ds18b20_recall_scratchpad(&sensor) == EDEV_OK);
    CHECK((sim.dev[0].config & DS18B20_CONFIG_RES_MASK) ==
          DS18B20_CONFIG_RES_11BIT);
    CHECK(sim.dev[0].th == 40);
    CHECK(sim.dev[0].tl == 10);

    ds18b20_scratchpad_t sp;
    CHECK(ds18b20_read_scratchpad(&sensor, &sp) == EDEV_OK);
    CHECK(sp.resolution == DS18B20_RES_11BIT);
    CHECK(sp.th == 40);
    CHECK(sp.tl == 10);

    /* ---- CRC errors are reported ---- */
    sim.dev[0].bad_crc = true;
    CHECK(ds18b20_read_scratchpad(&sensor, &sp) == EDEV_ERR_IO);
    sim.dev[0].bad_crc = false;

    /* ---- power-supply detection and parasite-power conversion ---- */
    bool parasite = true;
    CHECK(ds18b20_read_power_supply(&sensor, &parasite) == EDEV_OK);
    CHECK(!parasite);
    CHECK(!sensor.parasite);

    sim.dev[0].parasite = true;
    CHECK(ds18b20_read_power_supply(&sensor, &parasite) == EDEV_OK);
    CHECK(parasite);
    CHECK(sensor.parasite);

    int pullups = sim.n_pullups;
    CHECK(ds18b20_convert(&sensor) == EDEV_OK);
    CHECK(sim.pullup);
    CHECK(ds18b20_wait(&sensor, 1000) == EDEV_OK);
    CHECK(!sim.pullup);
    CHECK(sim.n_pullups == pullups + 2);

    CHECK(ds18b20_set_parasite_power(&sensor, false) == EDEV_OK);
    CHECK(!sensor.parasite);

    /* ---- conversion timeout ---- */
    CHECK(ds18b20_convert(&sensor) == EDEV_OK);
    sim.conversion_polls = 1000;
    CHECK(ds18b20_wait(&sensor, 2) == EDEV_ERR_TIMEOUT);

    /* ---- conversion times ---- */
    CHECK(ds18b20_conversion_ms(DS18B20_RES_9BIT) == DS18B20_CONV_MS_9BIT);
    CHECK(ds18b20_conversion_ms(DS18B20_RES_10BIT) == DS18B20_CONV_MS_10BIT);
    CHECK(ds18b20_conversion_ms(DS18B20_RES_11BIT) == DS18B20_CONV_MS_11BIT);
    CHECK(ds18b20_conversion_ms(DS18B20_RES_12BIT) == DS18B20_CONV_MS_12BIT);
    CHECK(ds18b20_conversion_ms((ds18b20_res_t)99) == DS18B20_CONV_MS_12BIT);

    /* ---- multi-drop search, including filtering a non-DS18B20 ---- */
    ds18b20_sim_init(&bus, &sim);

    uint8_t rom_a[8], rom_b[8], rom_c[8], other[8];
    make_rom(rom_a, 0x21);
    make_rom(rom_b, 0x42);
    make_rom(rom_c, 0x63);
    make_rom(other, 0x84);
    other[0] = 0x10;
    other[7] = edev_onewire_crc8(other, 7);

    CHECK(ds18b20_sim_add(&sim, rom_c, 0x0190) == 0);
    CHECK(ds18b20_sim_add(&sim, other, 0x0190) == 1);
    CHECK(ds18b20_sim_add(&sim, rom_a, 0x0190) == 2);
    CHECK(ds18b20_sim_add(&sim, rom_b, 0x0190) == 3);

    ds18b20_search_t search;
    ds18b20_search_init(&search);

    uint8_t found[3][8];
    int found_count = 0;
    while (ds18b20_search_next(&bus, &search, rom) == EDEV_OK) {
        CHECK(found_count < 3);
        if (found_count < 3) memcpy(found[found_count], rom, 8);
        found_count++;
    }
    CHECK(found_count == 3);
    CHECK(rom_equal(found[0], rom_a) || rom_equal(found[0], rom_b) ||
          rom_equal(found[0], rom_c));
    CHECK(rom_equal(found[1], rom_a) || rom_equal(found[1], rom_b) ||
          rom_equal(found[1], rom_c));
    CHECK(rom_equal(found[2], rom_a) || rom_equal(found[2], rom_b) ||
          rom_equal(found[2], rom_c));
    CHECK(!rom_equal(found[0], found[1]));
    CHECK(!rom_equal(found[1], found[2]));

    /* ---- more argument checks ---- */
    CHECK(ds18b20_read_raw(NULL, &raw) == EDEV_ERR_INVAL);
    CHECK(ds18b20_read_raw(&sensor, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_convert(NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_wait(NULL, 1) == EDEV_ERR_INVAL);
    CHECK(ds18b20_get_resolution(NULL, &res) == EDEV_ERR_INVAL);
    CHECK(ds18b20_get_resolution(&sensor, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_alarm(NULL, &alarm) == EDEV_ERR_INVAL);
    CHECK(ds18b20_alarm(&sensor, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_read_power_supply(NULL, &parasite) == EDEV_ERR_INVAL);
    CHECK(ds18b20_read_power_supply(&sensor, NULL) == EDEV_ERR_INVAL);
    CHECK(ds18b20_search_next(NULL, &search, rom) == EDEV_ERR_INVAL);
    CHECK(ds18b20_search_next(&bus, NULL, rom) == EDEV_ERR_INVAL);
    CHECK(ds18b20_search_next(&bus, &search, NULL) == EDEV_ERR_INVAL);

    return TEST_SUMMARY();
}
