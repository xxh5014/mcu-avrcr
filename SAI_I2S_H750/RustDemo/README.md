# STM32H750 Rust UART demo

This `no_std` Rust static library is called once during firmware startup. It
checks a small arithmetic expression and writes the result through the existing
USART2 HAL driver (PA2 TX, 115200 baud).

## Requirements

- Current stable Rust toolchain with Cargo
- Rust target `thumbv7em-none-eabihf`
- Existing `arm-none-eabi-gcc` toolchain used by the firmware

Install the embedded Rust target once with:

```sh
rustup target add thumbv7em-none-eabihf
```

The root CMake build invokes Cargo automatically. The firmware should print
`Rust demo PASS: 1 + 2 + 3 = 6` on USART2 after initialization. A UART failure
or failed self-check enters the firmware error handler.
