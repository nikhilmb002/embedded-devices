# SSD1306 demo

Cycles through shapes, text, icons, a live counter (partial flush),
contrast/invert and hardware scrolling.

## Build and run on Pico 2

Connect a 128×64 I2C SSD1306 at address `0x3C` using the
[wiring guide](../../docs/wiring/pico2_ssd1306.md). The demo uses GP4 for SDA
and GP5 for SCL.

Install CMake, Ninja, a native C/C++ compiler, and the Arm GNU toolchain with
Newlib. From the repository root, run the following commands. Use an existing
Pico SDK 2.3.1 checkout if you already have one.

```sh
git clone --branch 2.3.1 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git ../pico-sdk
cmake -S examples/ssd1306_demo -B build-pico -G Ninja -DPICO_BOARD=pico2 -DPICO_SDK_PATH="$PWD/../pico-sdk"
cmake --build build-pico
```

Hold BOOTSEL while plugging the Pico 2 into USB. Copy
`build-pico/ssd1306_demo.uf2` to the mounted drive. The board reboots and
cycles through the demos. Optional UART output runs at 115200 baud.

If your own Pico SDK project uses this library through `add_subdirectory()`,
set `EDEV_BUILD_EXAMPLES=ON` before configuring to build the same demo there.
