#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Run this from the game menu. It copies the Amiga add-ons from the USB stick to the SD card
# and changes only the Amiga lines in the box's own pandory.xml.
# The first run keeps the original file as pandory.xml.original (see restore-config.sh).
USB="${USB_DIR:-/media/usb0}"
SD="${SD_DIR:-$(head -n 1 /tmp/pandory_root 2>/dev/null)}"
[ -n "$SD" ] || SD=/mnt/sdcard/pandory/
SD="${SD%/}"
C="$USB/pandory_config"
L="$C/install-log.txt"
CUR="$SD/pandory.xml"
KEEP="$SD/pandory.xml.original"
TMP="$SD/pandory.xml.tmp"
same() { A=$(md5sum < "$1"); B=$(md5sum < "$2"); [ -n "$A" ] && [ "$A" = "$B" ]; }
say() { echo "$*" >> "$L"; }
fail() { say "FAILED: $*"; rm -f "$TMP" "$TMP.2"; sync; exit 1; }

echo "started" > "$L"
[ -s "$SD/cores/puae_libretro.so" ] || fail "Amiga emulator not found in $SD/cores"
[ -s "$CUR" ] || fail "no pandory.xml in $SD"

for N in tbpuae puaepad puae500 puaelight puaenew puaenewpad; do
    [ -s "$C/${N}_libretro.so" ] || fail "$N is missing on the stick, config not changed"
done
for N in tbpuae puaepad puae500 puaelight puaenew puaenewpad; do
    NEW="$C/${N}_libretro.so"; OLD="$SD/cores/${N}_libretro.so"
    if [ -s "$OLD" ] && same "$NEW" "$OLD"; then say "OK: $N is up to date"; continue; fi
    cat "$NEW" > "$OLD.tmp" 2>> "$L"
    same "$NEW" "$OLD.tmp" || { rm -f "$OLD.tmp"; fail "could not copy $N, config not changed"; }
    sync; mv -f "$OLD.tmp" "$OLD"; sync
    say "OK: $N copied"
done

# the normal Amiga folders get the add-on with the button fix and the settings menu
sed -e 's/folder="amiga" core="puae"/folder="amiga" core="puaepad"/' \
    -e 's/folder="amiga1200" core="puae"/folder="amiga1200" core="puaepad"/' "$CUR" > "$TMP" || fail "could not write to the SD card"
grep -q 'folder="amiga" core="puaepad"' "$TMP" || fail "this pandory.xml has no standard Amiga line, config not changed"
# extra folders, only when they are not there yet
add() {
    grep -q "folder=\"$2\"" "$TMP" && return
    sed "/folder=\"amiga\" core=\"puaepad\"/a\\
        <emulator suffix=\"$1\" folder=\"$2\" core=\"$3\" videoDriver=\"drm\" forceWidth=\"1060\" forceHeight=\"660\"$4 />" "$TMP" > "$TMP.2" && mv -f "$TMP.2" "$TMP" || fail "could not add $2"
}
add "AMIGA 500"   amiga500        puae500    ""
add "AMIGA LIGHT" amiga-light     puaelight  ' extra="aga"'
add "AMIGA NEW"   amiga-new       puaenewpad ' extra="aga"'
add "AMIGA BALL"  amiga-trackball tbpuae     ' extra="aga"'
grep -q '</pandory>' "$TMP" || fail "the new config is incomplete, nothing changed"

if same "$TMP" "$CUR"; then
    rm -f "$TMP"; say "OK: config was already right"
else
    if [ ! -s "$KEEP" ]; then
        cat "$CUR" > "$KEEP.tmp" && same "$CUR" "$KEEP.tmp" && mv "$KEEP.tmp" "$KEEP" || fail "could not make a backup"
    fi
    sync; mv -f "$TMP" "$CUR" || fail "could not replace pandory.xml"
    say "OK: config changed"
fi
for D in amiga amiga500 amiga-light amiga-new amiga-trackball; do mkdir -p "$USB/roms_pandory/$D"; done
say "DONE, restart the box"
sync
