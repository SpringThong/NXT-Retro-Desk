#!/bin/sh
# Common session / OTA lifecycle. Change no firmware files or CPU clocks.
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$DIR" || exit 1
export NXT_DESK_ROOT="$DIR"
export NXT_DESK_RES="$DIR/res"
export NXT_DESK_ROM="${NXT_DESK_ROM:-nxredux}"
export SDCARD_PATH="${SDCARD_PATH:-/mnt/SDCARD}"
export NXT_DESK_RUN="/tmp/nxt-retro-desk-$(id -u)"
LOG="$DIR/NXT_Desk_Log.txt"
case "$(uname -m)" in aarch64|arm64) ;; *) printf '%s\n' 'NXT Desk 2.1 requires 64-bit TrimUI Brick / Brick Pro / Smart Pro S firmware.' > "$LOG"; exit 1 ;; esac
if [ -z "${NXT_DESK_DATA:-}" ]; then
    NXT_DESK_DATA="${SHARED_USERDATA_PATH:-$SDCARD_PATH/Desk/Userdata}/nxt-retro-desk"
    export NXT_DESK_DATA
fi
mkdir -p "$NXT_DESK_DATA" "$NXT_DESK_DATA/logs" "$SDCARD_PATH/Desk/Wallpapers" || exit 1
LOGDIR="$NXT_DESK_DATA/logs"
export LD_LIBRARY_PATH="$DIR/bin/tg5040:/usr/trimui/lib:${LD_LIBRARY_PATH:-}:/usr/lib:/lib"
# OTA from 1.6 installs the iPhone helper without the execute bit.
chmod 755 "$DIR/bin/tg5040/nxt-desk-ancs" 2>/dev/null || :
[ ! -r "$DIR/bin/tg5040/libnxtdesk_osd.so" ] || cp "$DIR/bin/tg5040/libnxtdesk_osd.so" /tmp/nxt-desk-overlay.so
if [ -d /tmp/trimui_osd ]; then /bin/sh "$DIR/overlay-setup.sh" disable >> "$LOGDIR/overlay-migration.txt" 2>&1; fi
BIN="$DIR/bin/tg5040/nxt-retro-desk"
STATE="$NXT_DESK_RUN/state"
NXT_EXPECTED_VERSION=$("$BIN" --session-version 2>/dev/null)
[ -n "$NXT_EXPECTED_VERSION" ] || exit 1
if [ -r "$STATE" ]; then
    read OLD_VIS OLD_PID OLD_VER < "$STATE"
    if [ "$OLD_VER" != "$NXT_EXPECTED_VERSION" ] && [ -r "/proc/$OLD_PID/comm" ]; then
        read OLD_COMM < "/proc/$OLD_PID/comm"
        if [ "$OLD_COMM" = nxt-retro-desk ]; then
            kill -TERM "$OLD_PID" 2>/dev/null || :
            NXT_WAIT_OLD=0
            while kill -0 "$OLD_PID" 2>/dev/null && [ "$NXT_WAIT_OLD" -lt 50 ]; do sleep 0.1; NXT_WAIT_OLD=$((NXT_WAIT_OLD+1)); done
            if kill -0 "$OLD_PID" 2>/dev/null; then printf '%s\n' 'Desk cũ chưa thoát. Khởi động lại Brick sau khi cập nhật.' > "$LOG"; exit 1; fi
        fi
    fi
fi
LAUNCH_PID=""
"$BIN" --attach >/dev/null 2>&1
ATTACH=$?
if [ "$ATTACH" -eq 1 ]; then
    rm -f "$STATE"
    "$BIN" --session > "$LOGDIR/nxt-retro-desk.txt" 2>&1 &
    LAUNCH_PID=$!
elif [ "$ATTACH" -ne 0 ]; then exit "$ATTACH"; fi
WAIT=0
while [ "$WAIT" -lt 300 ]; do
    if [ -f "$STATE" ]; then
        read VIS SPID SESSION_VER < "$STATE"
        if [ "$VIS" = VISIBLE ] && { [ -z "$LAUNCH_PID" ] || [ "$SPID" = "$LAUNCH_PID" ]; }; then break; fi
    fi
    if [ -n "$LAUNCH_PID" ] && ! kill -0 "$LAUNCH_PID" 2>/dev/null; then cp "$LOGDIR/nxt-retro-desk.txt" "$LOG" 2>/dev/null || :; exit 1; fi
    WAIT=$((WAIT+1)); sleep 0.1
done
[ "$WAIT" -lt 300 ] || exit 1
while [ -f "$STATE" ]; do read VIS SPID SESSION_VER < "$STATE"; [ "$VIS" = VISIBLE ] || break; kill -0 "$SPID" 2>/dev/null || break; sleep 0.1; done
cp "$LOGDIR/nxt-retro-desk.txt" "$LOG" 2>/dev/null || :
if [ -f "$DIR/.ota-ready" ]; then
    NXT_STOP_WAIT=0
    while kill -0 "$SPID" 2>/dev/null && [ "$NXT_STOP_WAIT" -lt 100 ]; do sleep 0.1; NXT_STOP_WAIT=$((NXT_STOP_WAIT+1)); done
    if kill -0 "$SPID" 2>/dev/null; then printf '%s\n' 'OTA: Desk chưa thoát; giữ nguyên ứng dụng.' >> "$LOG"; exit 1; fi
    { IFS= read -r NXT_ZIP; IFS= read -r NXT_SHA; IFS= read -r NXT_ROM; } < "$DIR/.ota-ready"
    rm -f "$DIR/.ota-ready"
    if "$BIN" --install-update "$DIR" "$NXT_ZIP" "$NXT_SHA" "$NXT_ROM" >> "$LOGDIR/ota-install.txt" 2>&1; then exec /bin/sh "$DIR/launch.sh"; fi
fi
