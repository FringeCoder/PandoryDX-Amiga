#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Builds the small add-ons for the box (ARM Cortex-A7). Needs clang, lld and llvm-strip; no ARM libraries.
set -e
cd "$(dirname "$0")"
OUT="${1:-../stick/pandory_config}"
build() {   # name, source, options
    n=$1; s=$2; shift 2
    clang -O2 -fPIC -fvisibility=hidden -fno-stack-protector -Wall -Wextra --target=arm-linux-gnueabihf \
        -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-builtin "$@" -c "$s" -o "/tmp/$n.o"
    ld.lld -shared -m armelf_linux_eabi --hash-style=both -soname "${n}_libretro.so" "/tmp/$n.o" -o "$OUT/${n}_libretro.so"
    "${STRIP:-llvm-strip}" "$OUT/${n}_libretro.so"
    echo "built ${n}_libretro.so"
}
build puaepad    amigapad.c
build puae500    amigapad.c -DA500
build puaelight  amigapad.c -DLIGHT
build puaenewpad amigapad.c '-DBASE="puaenew"'
build tbpuae     tbpuae.c
