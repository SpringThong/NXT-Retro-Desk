#!/bin/sh
# Opt-in wrappers for the user's other NXT Tools paks. Reversible, no ROM files modified.
DESK_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
TOOLS_DIR=$(dirname -- "$DESK_DIR")
MODE=${1:-disable}
LIB="$DESK_DIR/bin/tg5040/libnxtdesk_osd.so"
if [ "$MODE" = enable ]; then
    [ -r "$LIB" ] || exit 1
    cp "$LIB" /tmp/nxt-desk-overlay.so || exit 1
fi
for APP in "$TOOLS_DIR"/NXT*.pak "$TOOLS_DIR"/NXT* "$TOOLS_DIR"/Nxt_*; do
    [ -d "$APP" ] || continue
    [ "$APP" != "$DESK_DIR" ] || continue
    LAUNCH="$APP/launch.sh"
    BACKUP="$APP/.nxt-desk-launch.original"
    [ -f "$LAUNCH" ] || continue
    if [ "$MODE" = enable ]; then
        if head -n 3 "$LAUNCH" | grep -q 'NXT_DESK_OVERLAY_WRAPPER'; then continue; fi
        # An app update may have replaced our wrapper. Back up that newer launcher,
        # so toggling the overlay off will not roll the app back to an older version.
        cp -p "$LAUNCH" "$BACKUP" || exit 1
        chmod 755 "$BACKUP"
        cat > "$LAUNCH.nxt-new" <<'WRAPPER'
#!/bin/sh
# NXT_DESK_OVERLAY_WRAPPER
APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ -r /tmp/nxt-desk-overlay.so ]; then
    LD_PRELOAD="/tmp/nxt-desk-overlay.so${LD_PRELOAD:+:$LD_PRELOAD}"
    export LD_PRELOAD
    export LD_LIBRARY_PATH="/usr/trimui/lib:${LD_LIBRARY_PATH:-}:/usr/lib:/lib"
fi
exec "$APP_DIR/.nxt-desk-launch.original" "$@"
WRAPPER
        chmod 755 "$LAUNCH.nxt-new"
        mv "$LAUNCH.nxt-new" "$LAUNCH" || exit 1
    elif [ -f "$BACKUP" ] && head -n 3 "$LAUNCH" | grep -q 'NXT_DESK_OVERLAY_WRAPPER'; then
        mv "$BACKUP" "$LAUNCH" || exit 1
    fi
done
exit 0
