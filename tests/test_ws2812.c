#include "test.h"
#include "edev/backends/host_mock/led_mock.h"
#include "edev/drivers/led/ws2812.h"

static edev_led_bus_t bus;
static led_mock_t     mock;
static ws2812_t       strip;
static uint8_t        frame[WS2812_FRAME_BYTES(4)];
static uint8_t        big_frame[WS2812_FRAME_BYTES(40)];

int main(void) {
    
    led_mock_init(&bus, &mock);

    /* ---- init validates its arguments and does not touch the bus ---- */
    CHECK(ws2812_init(NULL,   &bus, frame, 4, WS2812_ORDER_GRB) == EDEV_ERR_INVAL);
    CHECK(ws2812_init(&strip, NULL, frame, 4, WS2812_ORDER_GRB) == EDEV_ERR_INVAL);
    CHECK(ws2812_init(&strip, &bus, NULL,  4, WS2812_ORDER_GRB) == EDEV_ERR_INVAL);
    CHECK(ws2812_init(&strip, &bus, frame, 0, WS2812_ORDER_GRB) == EDEV_ERR_INVAL);
    CHECK(ws2812_init(&strip, &bus, frame, 4, (ws2812_order_t)99) == EDEV_ERR_INVAL);
    CHECK(mock.n_writes == 0 && mock.n_latches == 0);

    CHECK(ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_GRB) == EDEV_OK);
    CHECK(mock.n_writes == 0 && mock.n_latches == 0);

    /* ---- a fresh strip shows black: one latch, 4 LEDs x 3 bytes ---- */
    CHECK(ws2812_show(&strip) == EDEV_OK);
    CHECK(mock.frame_len == 12);
    CHECK(mock.n_latches == 1);
    for (size_t i = 0; i < 12; i++) CHECK(mock.frame[i] == 0);

    /* ---- GRB wire order: R,G,B = 1,2,3 goes out as G,R,B ---- */
    CHECK(ws2812_set_pixel(&strip, 0, 1, 2, 3) == EDEV_OK);
    CHECK(ws2812_show(&strip) == EDEV_OK);
    CHECK(mock.frame[0] == 2 && mock.frame[1] == 1 && mock.frame[2] == 3);
    CHECK(mock.frame[3] == 0);

    /* ---- the other wire orders ---- */
    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_RGB);
    ws2812_set_pixel(&strip, 1, 10, 20, 30);
    ws2812_show(&strip);
    CHECK(mock.frame[3] == 10 && mock.frame[4] == 20 && mock.frame[5] == 30);

    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_BGR);
    ws2812_set_pixel(&strip, 0, 1, 2, 3);
    ws2812_show(&strip);
    CHECK(mock.frame[0] == 3 && mock.frame[1] == 2 && mock.frame[2] == 1);

    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_BRG);
    ws2812_set_pixel(&strip, 0, 1, 2, 3);
    ws2812_show(&strip);
    CHECK(mock.frame[0] == 3 && mock.frame[1] == 1 && mock.frame[2] == 2);

    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_GBR);
    ws2812_set_pixel(&strip, 0, 1, 2, 3);
    ws2812_show(&strip);
    CHECK(mock.frame[0] == 2 && mock.frame[1] == 3 && mock.frame[2] == 1);

    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_RBG);
    ws2812_set_pixel(&strip, 0, 1, 2, 3);
    ws2812_show(&strip);
    CHECK(mock.frame[0] == 1 && mock.frame[1] == 3 && mock.frame[2] == 2);

    /* ---- pixel access: packed color, read back, range checks ---- */
    ws2812_init(&strip, &bus, frame, 4, WS2812_ORDER_GRB);
    CHECK(ws2812_set_color(&strip, 2, WS2812_RGB(0x10, 0x20, 0x30)) == EDEV_OK);
    ws2812_rgb_t px;
    CHECK(ws2812_get_pixel(&strip, 2, &px) == EDEV_OK);
    CHECK(px.r == 0x10 && px.g == 0x20 && px.b == 0x30);
    CHECK(ws2812_set_pixel(&strip, 4, 1, 1, 1) == EDEV_ERR_INVAL);
    CHECK(ws2812_set_pixel(&strip, 1000, 1, 1, 1) == EDEV_ERR_INVAL);
    CHECK(ws2812_get_pixel(&strip, 4, &px) == EDEV_ERR_INVAL);
    CHECK(ws2812_get_pixel(&strip, 0, NULL) == EDEV_ERR_INVAL);

    /* ---- fill and clear ---- */
    CHECK(ws2812_fill(&strip, 255, 0, 0) == EDEV_OK);
    ws2812_show(&strip);
    for (size_t i = 0; i < 4; i++) {
        CHECK(mock.frame[i * 3]     == 0);       /* G */
        CHECK(mock.frame[i * 3 + 1] == 255);     /* R */
        CHECK(mock.frame[i * 3 + 2] == 0);       /* B */
    }
    CHECK(ws2812_clear(&strip) == EDEV_OK);
    ws2812_show(&strip);
    for (size_t i = 0; i < 12; i++) CHECK(mock.frame[i] == 0);

    /* ---- brightness scales the output but not the stored frame ---- */
    ws2812_fill(&strip, 255, 255, 255);
    CHECK(ws2812_set_brightness(&strip, 128) == EDEV_OK);
    ws2812_show(&strip);
    for (size_t i = 0; i < 12; i++) CHECK(mock.frame[i] == 128);
    ws2812_get_pixel(&strip, 0, &px);
    CHECK(px.r == 255 && px.g == 255 && px.b == 255);

    ws2812_set_brightness(&strip, 0);
    ws2812_show(&strip);
    for (size_t i = 0; i < 12; i++) CHECK(mock.frame[i] == 0);

    ws2812_set_brightness(&strip, 255);
    ws2812_show(&strip);
    for (size_t i = 0; i < 12; i++) CHECK(mock.frame[i] == 255);

    /* ---- a long strip streams in several writes but latches once ---- */
    led_mock_init(&bus, &mock);
    CHECK(ws2812_init(&strip, &bus, big_frame, 40, WS2812_ORDER_GRB) == EDEV_OK);
    for (size_t i = 0; i < 40; i++)
        ws2812_set_pixel(&strip, i, (uint8_t)i, (uint8_t)(i + 1), (uint8_t)(i + 2));
    CHECK(ws2812_show(&strip) == EDEV_OK);
    CHECK(mock.n_writes == 3);                   /* 16 + 16 + 8 LEDs */
    CHECK(mock.n_latches == 1);
    CHECK(mock.frame_len == 120);
    for (size_t i = 0; i < 40; i++) {
        CHECK(mock.frame[i * 3]     == (uint8_t)(i + 1));   /* G */
        CHECK(mock.frame[i * 3 + 1] == (uint8_t)i);         /* R */
        CHECK(mock.frame[i * 3 + 2] == (uint8_t)(i + 2));   /* B */
    }

    /* ---- hsv ---- */
    ws2812_rgb_t c = ws2812_hsv(0, 255, 255);
    CHECK(c.r == 255 && c.g == 0 && c.b == 0);
    c = ws2812_hsv(86, 255, 255);
    CHECK(c.r == 0 && c.g == 255 && c.b == 0);
    c = ws2812_hsv(172, 255, 255);
    CHECK(c.r == 0 && c.g == 0 && c.b == 255);
    c = ws2812_hsv(77, 0, 200);                  /* no saturation = gray */
    CHECK(c.r == 200 && c.g == 200 && c.b == 200);
    c = ws2812_hsv(10, 255, 0);                  /* no value = black */
    CHECK(c.r == 0 && c.g == 0 && c.b == 0);

    /* ---- errors are reported, and the next show recovers ---- */
    CHECK(ws2812_show(NULL) == EDEV_ERR_INVAL);
    int latches = mock.n_latches;
    mock.fail_next = true;
    CHECK(ws2812_show(&strip) == EDEV_ERR_IO);
    CHECK(mock.n_latches == latches);
    CHECK(ws2812_show(&strip) == EDEV_OK);
    CHECK(mock.frame_len == 120);
    CHECK(mock.frame[0] == 1 && mock.frame[1] == 0 && mock.frame[2] == 2);

    return TEST_SUMMARY();
}