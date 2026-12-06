#!/bin/sh
# NXT Retro Desk 2.0 — NextUI Tools pak (Tools/tg5040/NXT Retro Desk.pak).
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
export PLATFORM="${PLATFORM:-tg5040}"
export NXT_DESK_ROM=nextui
export NXT_NXREDUX_SETTINGS_LIB="${SYSTEM_PATH:-/mnt/SDCARD/.system/$PLATFORM}/lib/libmsettings.so"
exec /bin/sh "$DIR/session-launch.sh"
