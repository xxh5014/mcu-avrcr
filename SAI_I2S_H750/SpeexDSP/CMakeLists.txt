file(GLOB SPEEXDSP_AEC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/libspeexdsp/*.c"
)

set(INCLUDE_STDINT "#include <stdint.h>")
set(SIZE16 int16_t)
set(USIZE16 uint16_t)
set(SIZE32 int32_t)
set(USIZE32 uint32_t)
set(SPEEXDSP_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/include")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/include/speex/speexdsp_config_types.h.in"
    "${SPEEXDSP_GENERATED_INCLUDE_DIR}/speex/speexdsp_config_types.h"
    @ONLY
)

add_library(speexdsp_aec STATIC ${SPEEXDSP_AEC_SOURCES})

target_include_directories(speexdsp_aec
    PUBLIC
        ${SPEEXDSP_GENERATED_INCLUDE_DIR}
        ${SPEEXDSP_GENERATED_INCLUDE_DIR}/speex
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/libspeexdsp
)

target_compile_definitions(speexdsp_aec PRIVATE
    FLOATING_POINT
    USE_KISS_FFT
    EXPORT=
)

target_link_libraries(speexdsp_aec PUBLIC m)
