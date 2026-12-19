# Contributing

Run the host tests before submitting a change.

```sh
cmake -S . -B build-host -G Ninja -DEDEV_BUILD_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

## Adding a driver

1. State the exact chip and the first operation you want to support. Link the
   manufacturer's datasheet and cite the relevant register and timing sections.
2. Put public headers under `include/edev/drivers/` and portable C under
   `src/drivers/`. Use the existing bus helpers and error codes. Keep board
   wiring, pin setup, and SDK headers in backends and examples.
3. Add a CMake target and a host test. Use expected bytes from the datasheet to
   check reads and writes, including their byte order. Exercise at least one
   error the caller needs to handle.
4. Document the module address, wiring, and one operation someone can reproduce.
   Report host tests, SDK builds, and physical measurements separately. For a
   hardware check, include the board, module, SDK version, and observed result.

The [ADS1115 reference](docs/ads1115-reference.md) walks through one complete
operation and shows how it maps to the existing driver and tests.
