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


搭建编译环境
sudo apt update
sudo apt install -y curl build-essential
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
source "$HOME/.cargo/env"
rustc --version
cargo --version
rustup update stable
rustup default stable
rustup target add thumbv7em-none-eabihf
rustc --version
cargo --version
arm-none-eabi-gcc --version
rustup target list --installed

在顶层CMakeLists.txt加入以下：
# Build the no_std Rust demo as a static library for STM32H750.
find_program(CARGO_EXECUTABLE cargo)
if(NOT CARGO_EXECUTABLE)
    message(FATAL_ERROR "Rust demo requires Cargo (install the current stable Rust toolchain).")
endif()

set(RUST_TARGET thumbv7em-none-eabihf)
set(RUST_TARGET_DIR ${CMAKE_CURRENT_BINARY_DIR}/rust-target)
set(RUST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/RustDemo)
set(RUST_DEMO_LIBRARY ${RUST_TARGET_DIR}/${RUST_TARGET}/release/librust_uart_demo.a)

add_custom_command(
    OUTPUT ${RUST_DEMO_LIBRARY}
    COMMAND ${CMAKE_COMMAND} -E env
        "CARGO_TARGET_DIR=${RUST_TARGET_DIR}"
        "RUSTFLAGS=-C target-cpu=cortex-m7"
        ${CARGO_EXECUTABLE} build
        --manifest-path ${RUST_DEMO_DIR}/Cargo.toml
        --release
        --target ${RUST_TARGET}
    DEPENDS
        ${RUST_DEMO_DIR}/Cargo.toml
        ${RUST_DEMO_DIR}/src/lib.rs
    WORKING_DIRECTORY ${RUST_DEMO_DIR}
    COMMENT "Building STM32H750 Rust UART demo"
    VERBATIM
)
add_custom_target(rust_uart_demo_build DEPENDS ${RUST_DEMO_LIBRARY})
add_dependencies(${PROJECT_NAME} rust_uart_demo_build)
target_link_libraries(${PROJECT_NAME} ${RUST_DEMO_LIBRARY})


