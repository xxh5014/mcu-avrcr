cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME SAI_I2S_H750)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O1 -g2")#xhx
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

add_subdirectory(Opus)#xhx

# Build the SpeexDSP acoustic echo canceller.
add_subdirectory(SpeexDSP)#xhx

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# XHX Add user sources
add_subdirectory(User)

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

# XHX Add DSP Include paths
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Include
)
target_sources(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/CommonTables/arm_common_tables.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/CommonTables/arm_const_structs.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/FastMathFunctions/arm_cos_f32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_bitreversal.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_bitreversal2.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_cfft_f32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_cfft_init_f32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_cfft_radix8_f32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_rfft_fast_f32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/DSP/Source/TransformFunctions/arm_rfft_fast_init_f32.c
)
target_compile_definitions(${PROJECT_NAME} PRIVATE
    ARM_DSP_CONFIG_TABLES
    ARM_FFT_ALLOW_TABLES
    ARM_FAST_ALLOW_TABLES
    ARM_TABLE_BITREVIDX_FLT_512
    ARM_TABLE_SIN_F32
    ARM_TABLE_TWIDDLECOEF_F32_512
    ARM_TABLE_TWIDDLECOEF_RFFT_F32_1024
)
# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
    speexdsp_aec #xhx
    opus
    # Add user defined libraries
)

target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    -Wl,-u,_printf_float
)
