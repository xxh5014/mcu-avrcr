
cmake_minimum_required(VERSION 3.22)

# ============================================================
# Opus 1.6.1 - STM32H750
# Static library
# ============================================================

project(opus LANGUAGES C)

# OFF: SILK FLOAT
# ON : SILK FIXED
option(OPUS_FIXED_POINT "Use SILK fixed-point implementation" OFF)

# ------------------------------------------------------------
# 1. Opus core
# ------------------------------------------------------------

set(OPUS_SOURCES
    src/opus.c
    src/opus_decoder.c
    src/opus_encoder.c
    src/extensions.c
    src/opus_multistream.c
    src/opus_multistream_encoder.c
    src/opus_multistream_decoder.c
    src/repacketizer.c
    src/opus_projection_encoder.c
    src/opus_projection_decoder.c
    src/mapping_matrix.c
)

# ------------------------------------------------------------
# 2. CELT common sources
# ------------------------------------------------------------

set(CELT_SOURCES
    celt/bands.c
    celt/celt.c
    celt/celt_encoder.c
    celt/celt_decoder.c
    celt/cwrs.c
    celt/entcode.c
    celt/entdec.c
    celt/entenc.c
    celt/kiss_fft.c
    celt/laplace.c
    celt/mathops.c
    celt/mdct.c
    celt/modes.c
    celt/pitch.c
    celt/celt_lpc.c
    celt/quant_bands.c
    celt/rate.c
    celt/vq.c
)

# ------------------------------------------------------------
# 3. SILK common sources
# ------------------------------------------------------------

file(GLOB SILK_COMMON_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/silk/*.c"
)

# ------------------------------------------------------------
# 4. Select SILK FLOAT or FIXED
# ------------------------------------------------------------

if(OPUS_FIXED_POINT)

    message(STATUS "Opus: SILK FIXED selected")

    file(GLOB SILK_IMPL_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/silk/fixed/*.c"
    )

else()

    message(STATUS "Opus: SILK FLOAT selected")

    file(GLOB SILK_IMPL_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/silk/float/*.c"
    )

    list(APPEND OPUS_SOURCES
        src/analysis.c
        src/mlp.c
        src/mlp_data.c
    )

endif()

# ------------------------------------------------------------
# 5. Create static library
# ------------------------------------------------------------

add_library(opus STATIC
    ${OPUS_SOURCES}
    ${CELT_SOURCES}
    ${SILK_COMMON_SOURCES}
    ${SILK_IMPL_SOURCES}
)

# ------------------------------------------------------------
# 6. Include directories
# ------------------------------------------------------------

target_include_directories(opus PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(opus PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/celt
    ${CMAKE_CURRENT_SOURCE_DIR}/silk
    ${CMAKE_CURRENT_SOURCE_DIR}/silk/float
    ${CMAKE_CURRENT_SOURCE_DIR}/silk/fixed
)

# ------------------------------------------------------------
# 7. Compile definitions
# ------------------------------------------------------------

target_compile_definitions(opus PRIVATE
    OPUS_BUILD
    VAR_ARRAYS
)

if(OPUS_FIXED_POINT)
    target_compile_definitions(opus PRIVATE
        FIXED_POINT
    )
endif()

# ------------------------------------------------------------
# 8. C language standard
# ------------------------------------------------------------

set_target_properties(opus PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS ON
)

# ------------------------------------------------------------
# 9. Math library
# ------------------------------------------------------------

if(NOT CMAKE_CROSSCOMPILING)
    target_link_libraries(opus PUBLIC m)
else()
    target_link_libraries(opus PUBLIC m)
endif()
