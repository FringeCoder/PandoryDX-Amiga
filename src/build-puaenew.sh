#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Builds puaenew_libretro.so: P-UAE 2.6.1 from libretro, unmodified source, for the box's old system library.
# Needs git, make and: pip install ziglang
set -e
OUT="$(cd "$(dirname "$0")/../stick/pandory_config" && pwd)"
W="${1:-/tmp/puaenew-build}"
COMMIT=7cb57adb4b83f7d00c02c34f84a400afd4d0613e
mkdir -p "$W/bin"
for t in cc c++; do
    printf '#!/bin/sh\nexec python3 -m ziglang %s -target arm-linux-gnueabihf.2.15 -mcpu=cortex_a7 -fno-sanitize=undefined "$@"\n' "$t" > "$W/bin/z$t"
done
printf '#!/bin/sh\nexec python3 -m ziglang ar "$@"\n' > "$W/bin/zar"
chmod +x "$W"/bin/*
[ -d "$W/src" ] || git clone -b 2.6.1 --single-branch https://github.com/libretro/libretro-uae "$W/src"
cd "$W/src"
git checkout -q "$COMMIT"
make -j"$(nproc)" platform=unix CC="$W/bin/zcc" CXX="$W/bin/zc++" AR="$W/bin/zar" CC_AS="$W/bin/zcc" \
    PLATFLAGS="-O3 -marm -fomit-frame-pointer -fno-strict-aliasing -fwrapv -fcommon -w"
cp puae2021_libretro.so "$OUT/puaenew_libretro.so"
echo "built puaenew_libretro.so"
