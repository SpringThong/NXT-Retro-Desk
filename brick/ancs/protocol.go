// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"strings"
)

type event struct {
	Kind, Flags, Category byte
	UID                   uint32
}

func parseEvent(b []byte) (event, bool) {
	if len(b) != 8 || b[0] > 2 {
		return event{}, false
	}
	return event{b[0], b[1], b[2], binary.LittleEndian.Uint32(b[4:])}, true
}
func attributesRequest(uid uint32) []byte {
	b := []byte{0, 0, 0, 0, 0, 0, 1, 160, 0, 2, 120, 0, 3, 0, 2}
	binary.LittleEndian.PutUint32(b[1:], uid)
	return b
}

// Attribute IDs must match the request in order. Empty strings are valid.
func attributes(uid uint32, b []byte) ([4]string, bool, error) {
	var a [4]string
	if len(b) < 5 {
		return a, false, nil
	}
	if len(b) > 4096 || b[0] != 0 || binary.LittleEndian.Uint32(b[1:]) != uid {
		return a, false, errors.New("invalid response header")
	}
	b = b[5:]
	for i := range a {
		if len(b) < 3 {
			return a, false, nil
		}
		n := int(binary.LittleEndian.Uint16(b[1:3]))
		if b[0] != byte(i) || n > 2048 {
			return a, false, fmt.Errorf("invalid attribute %d", i)
		}
		if len(b) < 3+n {
			return a, false, nil
		}
		a[i] = strings.ToValidUTF8(strings.ReplaceAll(string(b[3:3+n]), "\x00", ""), "�")
		b = b[3+n:]
	}
	return a, true, nil
}
func appName(id string) string {
	names := map[string]string{"com.apple.incallservice": "Điện thoại", "com.apple.telephonyutilities.callservicesd": "Điện thoại", "vn.com.vng.zingalo": "Zalo", "vn.vncom.zing.zalo": "Zalo", "vn.com.zing.zalo": "Zalo", "ph.telegra.telegraph": "Telegram", "com.google.gmail": "Gmail", "com.microsoft.office.outlook": "Outlook", "com.burbn.instagram": "Instagram", "com.google.ios.youtube": "YouTube", "com.spotify.client": "Spotify", "com.apple.mobilesms": "Tin nhắn", "com.apple.mobilephone": "Điện thoại", "com.apple.facetime": "FaceTime", "com.facebook.messenger": "Messenger", "com.zing.zalo": "Zalo", "com.vng.zalo": "Zalo", "vn.com.vng.zalo": "Zalo", "net.whatsapp.whatsapp": "WhatsApp", "com.facebook.facebook": "Facebook", "com.apple.mobilemail": "Mail"}
	if name := names[strings.ToLower(id)]; name != "" {
		return name
	}
	return "Ứng dụng"
}

// The app identifier followed by NUL and the DisplayName attribute may span multiple notifications.
func (r *reader) finishLookup(timeout bool) {
	b := r.fragment
	header := append(append([]byte{1}, []byte(r.lookupID)...), 0, 0)
	if !timeout && len(b) <= 4096 {
		if len(b) < len(header)+2 {
			return
		}
		if bytes.HasPrefix(b, header) {
			size := int(binary.LittleEndian.Uint16(b[len(header):]))
			start := len(header) + 2
			if size <= 512 {
				if len(b) < start+size {
					return
				}
				name := strings.TrimSpace(strings.ToValidUTF8(string(b[start:start+size]), ""))
				if name != "" && name != r.lookupID {
					if len(r.names) >= 256 {
						r.names = make(map[string]string)
					}
					r.names[r.lookupID] = name
					r.pendingDetail["app"] = name
				}
			}
		}
	}
	if !r.canceled {
		r.publishDetail(r.pendingDetail)
	}
	r.pendingDetail = nil
	r.lookupID = ""
	r.current = nil
	r.fragment = nil
	r.next()
}

func displayNotification(cat byte, a [4]string) (app, from, body string) {
	app = appName(a[0])
	from = strings.TrimSpace(a[1])
	sub := strings.TrimSpace(a[2])
	body = strings.TrimSpace(a[3])
	if cat == 1 || cat == 2 {
		// CallKit sometimes identifies the telephone service and puts the calling app in the subtitle.
		if app == "Điện thoại" {
			for _, label := range []string{"Zalo", "Messenger", "WhatsApp", "FaceTime", "Telegram"} {
				if strings.EqualFold(sub, label) || strings.EqualFold(sub, label+" Audio") || strings.EqualFold(sub, label+" Video") {
					app = label
					sub = ""
					break
				}
			}
		}
		generic := func(s string) bool {
			for _, g := range []string{"", "Điện thoại", "Phone", "Incoming call", "Missed call", "Cuộc gọi đến", "Cuộc gọi nhỡ", app} {
				if strings.EqualFold(s, g) {
					return true
				}
			}
			return false
		}
		if generic(from) {
			from = ""
			if !generic(sub) {
				from = sub
				sub = ""
			}
		}
	} else if strings.EqualFold(from, app) && sub != "" {
		from = sub
		sub = ""
	}
	if sub != "" && sub != body {
		body = strings.TrimSpace(sub + " " + body)
	}
	return
}
