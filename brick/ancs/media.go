// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"context"
	"fmt"
	"github.com/godbus/dbus/v5"
	"math"
	"strconv"
	"strings"
	"time"
)

const amsUUID = "89d3502b-0f36-433a-8ef4-c502ad55f8dc"
const rcUUID = "9b3c81d8-57b1-4a8a-b8df-0e56f7ca51c2"
const euUUID = "2f7cabce-808d-411f-9a0c-bb92ba96c102"

type mediaCommand struct {
	session string
	button  int
}
type ams struct {
	session              string
	rc, eu               dbus.ObjectPath
	commandsKnown        bool
	supported            [16]bool
	title, artist, album string
	state, pos, dur, vol int
	at, retry            time.Time
}

func (m *ams) clear() {
	if m.rc != "" || m.eu != "" {
		emit(msg{"t": "music_off"})
	}
	*m = ams{vol: -1}
}
func (r *reader) mediaCall(p dbus.ObjectPath, method string, args ...interface{}) error {
	ctx, cancel := context.WithTimeout(context.Background(), 2*time.Second)
	defer cancel()
	return r.bus.Object(bluez, p).CallWithContext(ctx, chars+"."+method, 0, args...).Err
}
func (r *reader) discoverMusic(o objectMap, dev dbus.ObjectPath) {
	var rc, eu dbus.ObjectPath
	for path, ifaces := range o {
		c := ifaces[chars]
		service, _ := c["Service"].Value().(dbus.ObjectPath)
		g := o[service][bluez+".GattService1"]
		if g["Device"].Value() != dev || g["UUID"].Value() != amsUUID {
			continue
		}
		switch c["UUID"].Value() {
		case rcUUID:
			rc = path
		case euUUID:
			eu = path
		}
	}
	m := &r.music
	if r.transport(o, dev) == linkClassic {
		return // AMS writes over BR/EDR wait for the ATT timeout and drop the link
	}
	changed := (m.rc != "" && (m.rc != rc || o[rc][chars]["Notifying"].Value() == false)) || (m.eu != "" && (m.eu != eu || o[eu][chars]["Notifying"].Value() == false))
	if changed {
		for _, p := range []dbus.ObjectPath{m.rc, m.eu} {
			if p != "" && o[p][chars]["Notifying"].Value() == true {
				r.mediaCall(p, "StopNotify")
			}
		}
		m.clear()
		r.lastCover = ""
	}
	if (rc == "" && eu == "") || (m.rc == rc && m.eu == eu) {
		return // nothing to subscribe yet: no back-off, so a late AMS is picked up at once
	}
	if time.Now().Before(m.retry) {
		return
	}
	m.retry = time.Now().Add(10 * time.Second)
	if m.rc == "" && rc != "" && okNotify(r.mediaCall(rc, "StartNotify")) {
		m.rc = rc
		m.vol = -1
		m.session = fmt.Sprintf("%x", time.Now().UnixNano())
		emit(msg{"t": "music_ready", "session": m.session})
	}
	if m.eu == "" && eu != "" && okNotify(r.mediaCall(eu, "StartNotify")) {
		for _, attrs := range [][]byte{{0, 1, 2}, {2, 0, 1, 2, 3}} {
			if r.mediaCall(eu, "WriteValue", attrs, map[string]dbus.Variant{"type": dbus.MakeVariant("request")}) != nil {
				r.mediaCall(eu, "StopNotify")
				return
			}
		}
		m.eu = eu
	}
}
func (r *reader) commandMusic(command mediaCommand) {
	if command.session != r.music.session {
		return
	}
	cmd := command.button
	m := &r.music
	if cmd < 0 || cmd >= len(m.supported) || m.rc == "" {
		emit(msg{"t": "music_error", "text": "iPhone chưa sẵn sàng điều khiển nhạc"})
		return
	}
	if cmd == 2 && m.commandsKnown && !m.supported[2] {
		if m.state == 1 {
			cmd = 1
		} else {
			cmd = 0
		}
	}
	if m.commandsKnown && !m.supported[cmd] {
		emit(msg{"t": "music_error", "text": "Trình phát iPhone chưa hỗ trợ nút này"})
		return
	}
	if err := r.mediaCall(m.rc, "WriteValue", []byte{byte(cmd)}, map[string]dbus.Variant{"type": dbus.MakeVariant("request")}); err != nil {
		emit(msg{"t": "music_error", "text": "iPhone chưa nhận lệnh nhạc"})
	}
}
func milliseconds(s string) (int, bool) {
	v, e := strconv.ParseFloat(s, 64)
	if e != nil || math.IsNaN(v) || v < 0 || v > 2147483 {
		return 0, false
	}
	return int(v * 1000), true
}
func (r *reader) musicSignal(p dbus.ObjectPath, v []byte) bool {
	m := &r.music
	if p == m.rc && p != "" {
		m.commandsKnown = true
		m.supported = [16]bool{}
		list := []int{}
		for _, b := range v {
			if int(b) < len(m.supported) {
				m.supported[b] = true
				list = append(list, int(b))
			}
		}
		emit(msg{"t": "music_cmds", "list": list})
		return true
	}
	if p != m.eu || p == "" {
		return false
	}
	if len(v) < 3 || len(v) > 4096 {
		return true
	}
	value := strings.ToValidUTF8(string(v[3:]), "")
	now := time.Now()
	switch v[0] {
	case 0:
		switch v[1] {
		case 1:
			f := strings.Split(value, ",")
			if len(f) != 3 {
				return true
			}
			pos, ok := milliseconds(f[2])
			if !ok {
				return true
			}
			m.pos = pos
			m.at = now
			m.state = 0
			if f[0] == "1" {
				m.state = 1
			}
		case 2:
			vol, e := strconv.ParseFloat(value, 64)
			if e != nil || math.IsNaN(vol) || vol < 0 || vol > 1 {
				return true
			}
			m.vol = int(math.Round(vol * 100))
		default:
			return true
		}
	case 2:
		if v[2]&1 != 0 && v[1] < 3 {
			value += "…"
		}
		switch v[1] {
		case 0:
			m.artist = value
		case 1:
			m.album = value
		case 2:
			m.title = value
		case 3:
			m.dur, _ = milliseconds(value)
		default:
			return true
		}
	default:
		return true
	}
	pos := m.pos
	if m.state == 1 && !m.at.IsZero() {
		pos += int(now.Sub(m.at) / time.Millisecond)
	}
	if m.dur > 0 && pos > m.dur {
		pos = m.dur
	}
	emit(msg{"t": "music", "title": m.title, "artist": m.artist, "album": m.album, "state": m.state, "pos": pos, "dur": m.dur, "vol": m.vol})
	if key := m.artist + "\x1f" + m.title; m.title != "" && key != r.lastCover && r.covers != nil {
		select {
		case r.covers <- coverJob{m.artist, m.title, m.album}:
			r.lastCover = key
		default:
		}
	}
	return true
}

func okNotify(err error) bool { return err == nil || alreadyNotifying(err) }
