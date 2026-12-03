#!/bin/sh
# NXT Retro Desk 1.6 Public — TrimUI Brick / Brick Pro Stock.
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$DIR" || exit 1
export NXT_DESK_ROM=stock
export SDCARD_PATH="${SDCARD_PATH:-/mnt/SDCARD}"
export NXT_DESK_DATA="$SDCARD_PATH/Desk/Userdata/stock"
export LD_LIBRARY_PATH="$DIR/bin/tg5040:/usr/trimui/lib:${LD_LIBRARY_PATH:-}:/usr/lib:/lib"
exec /bin/sh "$DIR/session-launch.sh"
