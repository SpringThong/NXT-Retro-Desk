// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"context"
	"encoding/binary"
	"fmt"
	"log"
	"time"

	"golang.org/x/sys/unix"
)

type aclStream struct {
	handle   uint16
	incoming bool
}
type channelKey struct {
	aclStream
	cid uint16
}
type signalingKey struct {
	aclStream
	id byte
}
type attTrace struct {
	fragments map[aclStream][]byte
	channels  map[channelKey]bool
	pending   map[signalingKey]bool
	unknown   map[channelKey]bool
	write     func(string)
}

func newATTTrace(write func(string)) *attTrace {
	return &attTrace{fragments: make(map[aclStream][]byte), channels: make(map[channelKey]bool), pending: make(map[signalingKey]bool), unknown: make(map[channelKey]bool), write: write}
}

// HCI monitor packets expose both directions after link-layer decryption.
// Decode public packet headers only, leaving message bodies and keys out of the log.
func observeATT(ctx context.Context, controller uint16) {
	fd, err := unix.Socket(unix.AF_BLUETOOTH, unix.SOCK_RAW|unix.SOCK_CLOEXEC|unix.SOCK_NONBLOCK, unix.BTPROTO_HCI)
	if err != nil {
		log.Printf("ATT monitor unavailable: %v", err)
		return
	}
	defer unix.Close(fd)
	if err = unix.Bind(fd, &unix.SockaddrHCI{Dev: 0xffff, Channel: 2}); err != nil {
		log.Printf("ATT monitor unavailable: %v", err)
		return
	}
	log.Printf("ATT monitor active controller=hci%d headers_only=true", controller)
	// Headers only, and rate limited: a long session must not fill the SD card.
	var budget int
	var window time.Time
	trace := newATTTrace(func(line string) {
		if time.Since(window) > 10*time.Minute {
			window, budget = time.Now(), 0
		}
		if budget++; budget <= 150 {
			log.Printf("WIRE hci%d %s", controller, line)
		} else if budget == 151 {
			log.Printf("WIRE hci%d · more ATT traffic not logged for this 10 minutes", controller)
		}
	})
	buffer := make([]byte, 65541)
	fds := []unix.PollFd{{Fd: int32(fd), Events: unix.POLLIN}}
	for ctx.Err() == nil {
		n, err := unix.Poll(fds, 500)
		if err == unix.EINTR {
			continue
		}
		if err != nil || fds[0].Revents&(unix.POLLHUP|unix.POLLERR|unix.POLLNVAL) != 0 {
			return
		}
		if n == 0 {
			continue
		}
		size, _, err := unix.Recvfrom(fd, buffer, 0)
		if err == unix.EAGAIN || err == unix.EINTR {
			continue
		}
		if err != nil {
			return
		}
		trace.monitor(controller, buffer[:size])
	}
}
func (t *attTrace) monitor(controller uint16, packet []byte) {
	if len(packet) < 6 || binary.LittleEndian.Uint16(packet[2:4]) != controller || len(packet) != 6+int(binary.LittleEndian.Uint16(packet[4:6])) {
		return
	}
	opcode := binary.LittleEndian.Uint16(packet[:2])
	data := packet[6:]
	switch opcode {
	case 2: // HCI command.
		if len(data) == 6 && binary.LittleEndian.Uint16(data[:2]) == 0x0406 && data[2] == 3 {
			t.write(fmt.Sprintf("host_disconnect handle=0x%04x reason=0x%02x", binary.LittleEndian.Uint16(data[3:5]), data[5]))
		}
	case 3: // HCI event.
		if len(data) == 6 && data[0] == 5 && data[1] == 4 && data[2] == 0 {
			t.forget(binary.LittleEndian.Uint16(data[3:5]))
		}
	case 4, 5: // ACL TX / RX.
		t.acl(opcode == 5, data)
	}
}
func (t *attTrace) forget(handle uint16) {
	for key := range t.fragments {
		if key.handle == handle {
			delete(t.fragments, key)
		}
	}
	for key := range t.channels {
		if key.handle == handle {
			delete(t.channels, key)
		}
	}
	for key := range t.pending {
		if key.handle == handle {
			delete(t.pending, key)
		}
	}
	for key := range t.unknown {
		if key.handle == handle {
			delete(t.unknown, key)
		}
	}
}
func (t *attTrace) acl(incoming bool, packet []byte) {
	if len(packet) < 4 || len(packet) != 4+int(binary.LittleEndian.Uint16(packet[2:4])) || len(packet) > 4104 {
		return
	}
	flags := binary.LittleEndian.Uint16(packet[:2])
	key := aclStream{handle: flags & 0x0fff, incoming: incoming}
	pb := (flags >> 12) & 3
	var buffer []byte
	if pb == 1 {
		if _, found := t.fragments[key]; !found {
			return
		}
		buffer = append(t.fragments[key], packet[4:]...)
	} else {
		if _, exists := t.fragments[key]; !exists && len(t.fragments) >= 128 {
			return
		}
		buffer = append([]byte(nil), packet[4:]...)
	}
	if len(buffer) > 4100 {
		delete(t.fragments, key)
		return
	}
	for len(buffer) >= 4 {
		length := 4 + int(binary.LittleEndian.Uint16(buffer[:2]))
		if length > 4100 {
			delete(t.fragments, key)
			return
		}
		if len(buffer) < length {
			break
		}
		cid := binary.LittleEndian.Uint16(buffer[2:4])
		t.sdu(key, cid, buffer[4:length])
		buffer = buffer[length:]
	}
	if len(buffer) > 0 {
		t.fragments[key] = buffer
	} else {
		delete(t.fragments, key)
	}
}
func (t *attTrace) sdu(key aclStream, cid uint16, data []byte) {
	if cid == 1 {
		for len(data) >= 4 {
			length := 4 + int(binary.LittleEndian.Uint16(data[2:4]))
			if len(data) < length {
				return
			}
			id, code := data[1], data[0]
			payload := data[4:length]
			if code == 2 && len(payload) == 4 {
				delete(t.pending, signalingKey{key, id})
				if binary.LittleEndian.Uint16(payload[:2]) == 31 && len(t.pending) < 128 {
					t.pending[signalingKey{key, id}] = true
				}
			}
			request := signalingKey{aclStream{key.handle, !key.incoming}, id}
			if code == 3 && len(payload) == 8 && t.pending[request] {
				if binary.LittleEndian.Uint16(payload[4:6]) == 0 && len(t.channels) < 128 {
					dcid, scid := binary.LittleEndian.Uint16(payload[:2]), binary.LittleEndian.Uint16(payload[2:4])
					t.channels[channelKey{aclStream{key.handle, !key.incoming}, dcid}] = true
					t.channels[channelKey{key, scid}] = true
					t.write(fmt.Sprintf("ATT channel handle=0x%04x response_rx=%t dcid=0x%04x scid=0x%04x", key.handle, key.incoming, dcid, scid))
					delete(t.pending, request)
				} else if binary.LittleEndian.Uint16(payload[4:6]) != 1 {
					delete(t.pending, request)
				}
			}
			data = data[length:]
		}
		return
	}
	channel := channelKey{key, cid}
	if cid == 4 {
		noteATT(linkLE)
	} else if cid >= 0x40 {
		// GATT on a dynamic channel: BR/EDR PSM 31 (LE ATT uses fixed CID 4).
		noteATT(linkClassic)
	}
	if cid != 4 && !t.channels[channel] {
		if cid >= 0x40 && !t.unknown[channel] && len(t.unknown) < 128 {
			t.unknown[channel] = true
			t.write(fmt.Sprintf("unmapped_l2cap handle=0x%04x rx=%t cid=0x%04x bytes=%d", key.handle, key.incoming, cid, len(data)))
		}
		return
	}
	if summary := attSummary(data); summary != "" {
		t.write(fmt.Sprintf("ATT handle=0x%04x rx=%t cid=0x%04x %s", key.handle, key.incoming, cid, summary))
	}
}
func attSummary(data []byte) string {
	if len(data) == 0 {
		return ""
	}
	line := fmt.Sprintf("opcode=0x%02x bytes=%d", data[0], len(data))
	switch data[0] {
	case 1:
		if len(data) == 5 {
			line += fmt.Sprintf(" request=0x%02x attribute=0x%04x error=0x%02x", data[1], binary.LittleEndian.Uint16(data[2:4]), data[4])
		}
	case 0x0a, 0x0c, 0x12, 0x16, 0x17, 0x1b, 0x1d, 0x52, 0xd2:
		if len(data) >= 3 {
			line += fmt.Sprintf(" attribute=0x%04x", binary.LittleEndian.Uint16(data[1:3]))
		}
	case 5:
		if len(data) > 1 && data[1] == 1 {
			for i := 2; i+4 <= len(data); i += 4 {
				if binary.LittleEndian.Uint16(data[i+2:i+4]) == 0x2902 {
					line += fmt.Sprintf(" CCCD=0x%04x", binary.LittleEndian.Uint16(data[i:i+2]))
				}
			}
		}
	}
	return line
}
