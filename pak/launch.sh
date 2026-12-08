#!/bin/sh
# NXT Retro Desk 2.1 — NX Redux Tools pak (Brick, Brick Pro and Smart Pro S share it).
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
export PLATFORM="${PLATFORM:-tg5040}"
export NXT_DESK_ROM=nxredux
export NXT_NXREDUX_SETTINGS_LIB="${SYSTEM_PATH:-/mnt/SDCARD/.system/$PLATFORM}/lib/libmsettings.so"
exec /bin/sh "$DIR/session-launch.sh"
