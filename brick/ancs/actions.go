// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"encoding/binary"
	"fmt"
	"log"
	"strings"

	"github.com/godbus/dbus/v5"
)

// ancsAction asks iOS to run a notification's positive (0) or negative (1)
// action, e.g. decline an incoming call. id is reader.id(): "<session>-<uid>".
type ancsAction struct {
	id     string
	action byte
}

func performRequest(uid uint32, action byte) []byte {
	b := []byte{2, 0, 0, 0, 0, action}
	binary.LittleEndian.PutUint32(b[1:], uid)
	return b
}

func (r *reader) perform(a ancsAction) {
	var session int64
	var uid uint32
	ok := false
	if _, err := fmt.Sscanf(a.id, "%x-%08x", &session, &uid); err == nil && session == r.session && r.cp != "" && r.subscribed {
		err := r.call(r.cp, chars+".WriteValue", performRequest(uid, a.action), map[string]dbus.Variant{"type": dbus.MakeVariant("request")}).Err
		if err != nil {
			log.Printf("ANCS action uid=%08x action=%d failed: %v", uid, a.action, err)
		} else {
			ok = true
			log.Printf("ANCS action uid=%08x action=%d sent", uid, a.action)
		}
	} else {
		log.Printf("ANCS action for %s ignored (session %x, subscribed %t)", a.id, r.session, r.subscribed)
	}
	emit(msg{"t": "action_result", "id": a.id, "ok": ok})
}

const batteryLevel = "00002a19-0000-1000-8000-00805f9b34fb"

// iOS publishes the standard Battery Service to bonded LE accessories.
// BlueZ exposes it as Battery1 when its battery plugin runs; otherwise read
// the Battery Level characteristic directly.
func (r *reader) readBattery() {
	if r.device == "" {
		return
	}
	var o objectMap
	if err := r.call("/", objects+".GetManagedObjects").Store(&o); err != nil {
		return
	}
	level := -1
	for path, ifs := range o {
		if !strings.HasPrefix(string(path), string(r.device)+"/") && path != r.device {
			continue
		}
		if b, ok := ifs[bluez+".Battery1"]; ok {
			if v, ok := b["Percentage"].Value().(byte); ok {
				level = int(v)
				break
			}
		}
		if c, ok := ifs[chars]; ok {
			if u, _ := c["UUID"].Value().(string); strings.EqualFold(u, batteryLevel) {
				var v []byte
				if err := r.call(path, chars+".ReadValue", map[string]dbus.Variant{}).Store(&v); err == nil && len(v) > 0 {
					level = int(v[0])
				}
			}
		}
	}
	if level >= 0 && level <= 100 && level != r.battery {
		r.battery = level
		emit(msg{"t": "battery", "v": level})
	}
}
