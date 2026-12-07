# SPDX-License-Identifier: GPL-3.0-only
# NXT Retro Desk — Brick frontend.
#   make host      headless host build (PNG screenshots, see src/plat_host.c)
#   make device    aarch64 build for TrimUI Brick / Brick Pro (tg5040) on NX Redux
TG5040   ?= /home/claude/tg5040/compiler
CROSS    ?= $(TG5040)/bin/aarch64-nextui-linux-gnu-
SYSROOT  ?= $(TG5040)/aarch64-nextui-linux-gnu/libc
VERSION  := 2.0
HOST_CFLAGS ?= $(shell pkg-config --cflags freetype2 libpng openssl) $(shell pkg-config --exists libjpeg && echo -DHAVE_JPEG)
HOST_LIBS_JPEG := $(shell pkg-config --exists libjpeg && pkg-config --libs libjpeg)
HOST_LIBS ?= $(shell pkg-config --libs freetype2 libpng openssl) $(HOST_LIBS_JPEG)

SRC := src/main.c src/compose.c src/focus.c src/theme.c src/ui.c src/overlay.c src/scr_main.c src/scr_desk.c src/fx.c src/lunar.c src/agenda.c src/agenda_ui.c src/about.c src/ota.c src/update_install.c \
       src/data.c src/music_session.c src/faces2.c src/bgact.c src/notes.c src/telex.c src/photopool.c src/clockgpu.c src/osk.c src/replies.c src/perf.c src/assets.c src/desktop_osd.c src/bt_ancs.c src/net.c src/hw.c src/session.c src/gfx.c src/font.c src/img.c src/third_party/cJSON.c
WARN := -Wall -Wno-misleading-indentation -Wno-unused-result -Wno-format-truncation -Wno-stringop-truncation

host: build/host/nxt-retro-desk
build/host/nxt-retro-desk: $(SRC) src/plat_host.c src/demo.c src/*.h
	@mkdir -p $(@D)
	gcc -O2 -g -DHOST $(WARN) -Isrc $(HOST_CFLAGS) $(SRC) src/plat_host.c src/demo.c -o $@ \
	    $(HOST_LIBS) -lz -lpthread -ldl -lm

device: build/tg5040/nxt-retro-desk build/tg5040/libnxtdesk_osd.so build/tg5040/nxt-desk-ancs

# iPhone (Bluetooth LE ANCS/AMS) helper, pure Go, vendored modules.
build/tg5040/nxt-desk-ancs: $(wildcard ancs/*.go) ancs/go.mod
	@mkdir -p $(@D)
	cd ancs && go test -mod=vendor ./... && CGO_ENABLED=0 GOOS=linux GOARCH=arm64 go build -buildvcs=false -mod=vendor -trimpath -ldflags="-s -w" -o ../$@ .
build/tg5040/nxt-retro-desk: $(SRC) src/plat_sdl.c src/*.h
	@mkdir -p $(@D)
	$(CROSS)gcc -O2 -mcpu=cortex-a53 -ffunction-sections -fdata-sections -DHAVE_JPEG $(WARN) -Isrc \
	    --sysroot=$(SYSROOT) -Ideps/tg5040/include -I$(SYSROOT)/usr/include/libpng12 \
	    $(SRC) src/plat_sdl.c -o $@ -Wl,--gc-sections -Ldeps/tg5040/lib \
	    -Wl,-Bstatic -lfreetype -lpng12 -ljpeg -lssl -lcrypto -lz -Wl,-Bdynamic -lSDL2 -lpthread -ldl -lm
	$(CROSS)strip $@

clean:
	rm -rf build
.PHONY: host device clean

build/tg5040/libnxtdesk_osd.so: overlay/sdl_overlay.c
	@mkdir -p $(@D)
	$(CROSS)gcc --sysroot=$(SYSROOT) -O2 -fPIC -shared -Isrc $< -o $@ -lSDL2 -ldl
	$(CROSS)strip $@
