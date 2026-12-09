#include "test.h"
#include "edev/backends/host_mock/onewire_mock.h"
#include "edev/bus/onewire_dev.h"

static edev_onewire_bus_t bus;
static onewire_mock_t     mock;
static edev_onewire_dev_t dev;

static void queue_bytes(onewire_mock_t *m, const uint8_t *data, size_t len) {
    m->read_len = 0;
    m->read_pos = 0;
    for (size_t i = 0; i < len; i++) {
        for (int bit = 0; bit < 8; bit++)
            m->read_bits[m->read_len++] = ((data[i] >> bit) & 1u) != 0;
    }
}

static bool logged_byte(const onewire_mock_t *m, size_t bit_offset, uint8_t expected) {
    if (bit_offset + 8 > m->write_len) return false;
    uint8_t v = 0;
    for (int bit = 0; bit < 8; bit++)
        if (m->write_log[bit_offset + (size_t)bit]) v |= (uint8_t)(1u << bit);
    return v == expected;
}

int main(void) {
    bool present = false;

    onewire_mock_init(&bus, &mock);

    /* ---- argument checks ---- */
    CHECK(edev_onewire_reset(NULL, &present) == EDEV_ERR_INVAL);
    CHECK(edev_onewire_reset(&bus, NULL) == EDEV_ERR_INVAL);
    CHECK(edev_onewire_write_bit(NULL, true) == EDEV_ERR_INVAL);
    CHECK(edev_onewire_read_bit(&bus, NULL) == EDEV_ERR_INVAL);
    CHECK(edev_onewire_set_pullup(NULL, true) == EDEV_ERR_INVAL);

    /* ---- reset/presence ---- */
    mock.present = false;
    CHECK(edev_onewire_reset(&bus, &present) == EDEV_OK);
    CHECK(!present);
    mock.present = true;
    CHECK(edev_onewire_reset(&bus, &present) == EDEV_OK);
    CHECK(present);
    CHECK(mock.n_resets == 2);

    /* ---- bytes are least-significant bit first ---- */
    mock.write_len = 0;
    edev_onewire_dev_init(&dev, &bus, NULL);
    CHECK(edev_onewire_write_byte(&dev, 0xA5) == EDEV_OK);
    CHECK(mock.write_len == 8);
    const bool a5[8] = { true, false, true, false, false, true, false, true };
    for (int i = 0; i < 8; i++) CHECK(mock.write_log[i] == a5[i]);

    uint8_t value = 0;
    uint8_t bits_3c = 0x3C;
    queue_bytes(&mock, &bits_3c, 1);
    CHECK(edev_onewire_read_byte(&dev, &value) == EDEV_OK);
    CHECK(value == 0x3C);

    /* ---- CRC-8/MAXIM known vector ---- */
    const uint8_t text[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    CHECK(edev_onewire_crc8(text, sizeof text) == 0xA1);

    /* ---- a supplied ROM is selected with MATCH ROM ---- */
    uint8_t rom[8] = { 0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00 };
    rom[7] = edev_onewire_crc8(rom, 7);

    mock.write_len = 0;
    edev_onewire_dev_init(&dev, &bus, rom);
    CHECK(edev_onewire_select(&dev) == EDEV_OK);
    CHECK(mock.n_resets == 3);
    CHECK(mock.write_len == 72);
    CHECK(logged_byte(&mock, 0, 0x55));
    for (int i = 0; i < 8; i++) CHECK(logged_byte(&mock, 8 + (size_t)i * 8, rom[i]));

    /* ---- without a ROM, SKIP ROM is used ---- */
    mock.write_len = 0;
    edev_onewire_dev_init(&dev, &bus, NULL);
    CHECK(edev_onewire_select(&dev) == EDEV_OK);
    CHECK(mock.write_len == 8);
    CHECK(logged_byte(&mock, 0, 0xCC));

    /* ---- READ ROM validates the CRC and stores the address ---- */
    mock.write_len = 0;
    queue_bytes(&mock, rom, 8);
    CHECK(edev_onewire_read_rom(&dev, rom) == EDEV_OK);
    CHECK(dev.rom_valid);
    CHECK(logged_byte(&mock, 0, 0x33));
    for (int i = 0; i < 8; i++) CHECK(dev.rom[i] == rom[i]);

    /* Bad CRC is reported and does not leave a valid ROM behind. */
    uint8_t bad[8] = { 0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00 };
    queue_bytes(&mock, bad, 8);
    CHECK(edev_onewire_read_rom(&dev, bad) == EDEV_ERR_IO);
    CHECK(!dev.rom_valid);

    /* ---- no presence is a NACK ---- */
    mock.present = false;
    CHECK(edev_onewire_select(&dev) == EDEV_ERR_NACK);
    mock.present = true;

    /* ---- strong pull-up is forwarded to the backend ---- */
    CHECK(edev_onewire_set_pullup(&bus, true) == EDEV_OK);
    CHECK(mock.pullup && mock.n_pullups == 1);
    CHECK(edev_onewire_set_pullup(&bus, false) == EDEV_OK);
    CHECK(!mock.pullup && mock.n_pullups == 2);

    /* ---- bus failures are reported ---- */
    mock.fail_next = true;
    CHECK(edev_onewire_reset(&bus, &present) == EDEV_ERR_IO);
    mock.fail_next = true;
    CHECK(edev_onewire_write_bit(&bus, true) == EDEV_ERR_IO);

    /* ---- search state starts clean ---- */
    edev_onewire_search_t search;
    edev_onewire_search_init(&search);
    CHECK(search.last_discrepancy == 0);
    CHECK(search.last_device == 0);
    CHECK(!search.started);

    return TEST_SUMMARY();
}
