#!/bin/sh
# NXT Retro Desk 1.6 Public — NX Redux Tools pak.
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
export PLATFORM="${PLATFORM:-tg5040}"
export NXT_DESK_ROM=nxredux
export NXT_NXREDUX_SETTINGS_LIB="${SYSTEM_PATH:-/mnt/SDCARD/.system/$PLATFORM}/lib/libmsettings.so"
exec /bin/sh "$DIR/session-launch.sh"
