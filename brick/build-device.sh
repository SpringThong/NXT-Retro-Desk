#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build NXT Retro Desk for tg5040 with a plain aarch64 GCC + the TrimUI SDK
# (the Makefile's `device` target does the same with the NextUI toolchain).
#   TRIMUI_CC=/path/aarch64-linux-gnu-gcc TRIMUI_SDK=/path/sdk sh build-device.sh
set -eu
: "${TRIMUI_CC:?Set TRIMUI_CC to the absolute path to aarch64-linux-gnu-gcc}"
: "${TRIMUI_SDK:?Set TRIMUI_SDK to the directory containing the extracted SDK usr/}"
cd "$(dirname "$0")"
mkdir -p build/tg5040
go_bin="${GO:-go}"
(cd ancs && "$go_bin" test -mod=vendor ./... && CGO_ENABLED=0 GOOS=linux GOARCH=arm64 "$go_bin" build -buildvcs=false -mod=vendor -trimpath -ldflags="-s -w" -o ../build/tg5040/nxt-desk-ancs .)
sources=$(find src -name '*.c' ! -name 'plat_host.c' ! -name 'demo.c' | sort)
"$TRIMUI_CC" -std=gnu11 -O2 -mcpu=cortex-a53 -ffunction-sections -fdata-sections -DHAVE_JPEG -Wall -Wno-misleading-indentation -Wno-unused-result -Wno-format-truncation -Wno-stringop-truncation \
 -Isrc -Ideps/tg5040/include -I"$TRIMUI_SDK/usr/include" -I"$TRIMUI_SDK/usr/include/libpng12" $sources \
 -Wl,--gc-sections,--allow-shlib-undefined -Ldeps/tg5040/lib -L"$TRIMUI_SDK/usr/lib" -Wl,-Bstatic -lfreetype -lpng12 -ljpeg -lssl -lcrypto -lz -Wl,-Bdynamic -lSDL2 -lpthread -ldl -lm -s -o build/tg5040/nxt-retro-desk
"$TRIMUI_CC" -O2 -fPIC -shared -Isrc -I"$TRIMUI_SDK/usr/include" overlay/sdl_overlay.c -L"$TRIMUI_SDK/usr/lib" -Wl,--allow-shlib-undefined -lSDL2 -ldl -s -o build/tg5040/libnxtdesk_osd.so
ls -l build/tg5040
