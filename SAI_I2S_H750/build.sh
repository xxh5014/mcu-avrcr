#!/usr/bin/env bash

set -e

# =========================
# 参数
# =========================
STLINK_SERIAL="310060000B0000543931574E" #st-info --probe 查看串口序列号
#STLINK_SERIAL="460040000E000054574E514E" #st-info --probe 查看串口序列号
PROJECT_NAME="SAI_I2S_H750" #$1
BIN_NAME="SAI_I2S"  #$2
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
PACK_BIN_FILE="${BIN_NAME}.bin"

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
cp "${BIN_FILE}" "${PACK_BIN_FILE}"

# =========================
# 3. 烧录 st-info --probe
# st-flash write "${BIN_FILE}" ${WRITE_ADDR}
# =========================

# =========================
# 4. 复位 st-info --probe
# st-flash reset
# =========================

# =========================
# 烧录逻辑
# =========================
if [ -n "$STLINK_SERIAL" ]; then
    # 变量存在且非空 → 使用 --serial
    echo "Flashing with serial: $STLINK_SERIAL"
    st-flash --serial "$STLINK_SERIAL" write "$BIN_FILE" "$WRITE_ADDR"
    st-flash --serial "$STLINK_SERIAL" reset
else
    # 变量不存在或为空 → 普通下载
    echo "Flashing without serial"
    st-flash write "$BIN_FILE" "$WRITE_ADDR"
    st-flash reset
fi


echo "=============================="
echo "✅ Done"
echo "=============================="