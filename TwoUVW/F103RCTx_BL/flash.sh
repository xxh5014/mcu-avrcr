#!/usr/bin/env bash

set -e

# =========================
# 参数
# =========================
PROJECT_NAME="F103RCTx_BL" #$1
BIN_NAME="BL"  #$2
WRITE_ADDR=0x08000000

# 默认值（防止不传参）
if [ -z "$PROJECT_NAME" ] || [ -z "$BIN_NAME" ]; then
    echo "Usage: $0 <PROJECT_NAME> <BIN_NAME>"
    echo "Example: $0 ExoUsbHubApp APP"
    exit 1
fi

BUILD_DIR="build"
ELF_FILE="${BUILD_DIR}/${PROJECT_NAME}.elf"
BIN_FILE="${BUILD_DIR}/${BIN_NAME}.bin"

echo "=============================="
echo "🚧 Build: ${PROJECT_NAME}"
echo "📦 BIN : ${BIN_NAME}"
echo "=============================="

rm -rf build    #xhx
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake   #xhx


# =========================
# 1. 编译
# =========================
cmake --build ${BUILD_DIR} -j --verbose

# =========================
# 2. ELF -> BIN
# =========================
arm-none-eabi-objcopy -O binary "${ELF_FILE}" "${BIN_FILE}"

# =========================
# 3. 烧录
# =========================
st-flash write "${BIN_FILE}" ${WRITE_ADDR}

# =========================
# 4. 复位
# =========================
st-flash reset

echo "=============================="
echo "✅ Done"
echo "=============================="