#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Puts the SD card's original pandory.xml back.
SD="${SD_DIR:-$(head -n 1 /tmp/pandory_root 2>/dev/null)}"
[ -n "$SD" ] || SD=/mnt/sdcard/pandory/
SD="${SD%/}"
USB="${USB_DIR:-/media/usb0}"
L="$USB/pandory_config/apply-log.txt"
same() { A=$(md5sum < "$1"); B=$(md5sum < "$2"); [ -n "$A" ] && [ "$A" = "$B" ]; }
say() { echo "$*"; echo "$*" >> "$L"; }
: > "$L"
KEEP="$SD/pandory.xml.original"
[ -s "$KEEP" ] || { say "Nothing to restore: no backup on the SD card"; exit 1; }
cat "$KEEP" > "$SD/pandory.xml.tmp" && same "$KEEP" "$SD/pandory.xml.tmp" || { rm -f "$SD/pandory.xml.tmp"; say "FAILED: nothing changed"; exit 1; }
sync
mv -f "$SD/pandory.xml.tmp" "$SD/pandory.xml" && sync && say "OK: original config restored, restart the box"
