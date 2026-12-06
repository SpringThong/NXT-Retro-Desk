// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"context"
	"encoding/binary"
	"fmt"
	"golang.org/x/sys/unix"
	"log"
	"strings"
	"sync"
	"time"
)

// Read controller disconnect events. The filter excludes ACL and notification payloads.
func observeDisconnects(ctx context.Context, controller uint16) {
	fd, err := unix.Socket(unix.AF_BLUETOOTH, unix.SOCK_RAW|unix.SOCK_CLOEXEC|unix.SOCK_NONBLOCK, unix.BTPROTO_HCI)
	if err != nil {
		log.Printf("HCI disconnect diagnostics unavailable: %v", err)
		return
	}
	defer unix.Close(fd)
	filter := make([]byte, 16)
	binary.LittleEndian.PutUint32(filter[0:4], 1<<4)           // HCI_EVENT_PKT.
	binary.LittleEndian.PutUint32(filter[4:8], 1<<3|1<<5|1<<8) // Connection, disconnect and encryption events.
	binary.LittleEndian.PutUint32(filter[8:12], 1<<16|1<<30)   // Key refresh and LE meta events.
	if err = unix.SetsockoptString(fd, 0, 2, string(filter)); err != nil {
		log.Printf("HCI disconnect filter unavailable: %v", err)
		return
	}
	// Observe the selected controller without sending commands or changing its power state.
	if err = unix.Bind(fd, &unix.SockaddrHCI{Dev: controller, Channel: 0}); err != nil {
		log.Printf("HCI disconnect listener unavailable: %v", err)
		return
	}
	log.Printf("HCI disconnect diagnostics active controller=hci%d", controller)
	buffer := make([]byte, 260)
	fds := []unix.PollFd{{Fd: int32(fd), Events: unix.POLLIN}}
	for ctx.Err() == nil {
		n, err := unix.Poll(fds, 500)
		if err == unix.EINTR {
			continue
		}
		if err != nil {
			log.Printf("HCI listener stopped: %v", err)
			return
		}
		if n == 0 {
			continue
		}
		if fds[0].Revents&(unix.POLLHUP|unix.POLLERR|unix.POLLNVAL) != 0 {
			return
		}
		size, _, err := unix.Recvfrom(fd, buffer, 0)
		if err == unix.EAGAIN || err == unix.EINTR {
			continue
		}
		if err != nil {
			return
		}
		if summary := controllerEvent(buffer[:size]); summary != "" {
			log.Printf("HCI controller=hci%d %s", controller, summary)
		}
		if address, transport, ok := connectionTransport(buffer[:size]); ok {
			noteLink(address, transport)
		}
	}
}
func disconnectEvent(packet []byte) (status byte, handle uint16, reason byte, ok bool) {
	if len(packet) != 7 || packet[0] != 4 || packet[1] != 5 || packet[2] != 4 {
		return 0, 0, 0, false
	}
	return packet[3], binary.LittleEndian.Uint16(packet[4:6]), packet[6], true
}

// All events are controller-wide. A connection event associates its handle with a peer.
func controllerEvent(packet []byte) string {
	if len(packet) < 3 || packet[0] != 4 || len(packet) != 3+int(packet[2]) {
		return ""
	}
	if status, handle, reason, ok := disconnectEvent(packet); ok {
		return fmt.Sprintf("disconnect status=0x%02x handle=0x%04x reason=0x%02x", status, handle, reason)
	}
	switch packet[1] {
	case 3:
		if len(packet) == 14 {
			return fmt.Sprintf("classic_connection status=0x%02x handle=0x%04x peer=%s encrypted=%d", packet[3], binary.LittleEndian.Uint16(packet[4:6]), hciAddress(packet[6:12]), packet[13])
		}
	case 8:
		if len(packet) == 7 {
			return fmt.Sprintf("encryption status=0x%02x handle=0x%04x enabled=%d", packet[3], binary.LittleEndian.Uint16(packet[4:6]), packet[6])
		}
	case 0x30:
		if len(packet) == 6 {
			return fmt.Sprintf("key_refresh status=0x%02x handle=0x%04x", packet[3], binary.LittleEndian.Uint16(packet[4:6]))
		}
	case 0x3e:
		if len(packet) >= 4 && ((packet[3] == 1 && len(packet) == 22) || (packet[3] == 0x0a && len(packet) == 34)) {
			return fmt.Sprintf("le_connection status=0x%02x handle=0x%04x role=%d address_type=%d peer=%s", packet[4], binary.LittleEndian.Uint16(packet[5:7]), packet[7], packet[8], hciAddress(packet[9:15]))
		}
	}
	return ""
}

// The iPhone can reach Desk over BR/EDR (GATT on PSM 31) or LE. iOS answers ANCS
// on both, but leaves AMS CCCD writes unanswered on BR/EDR until the ATT timeout.
const (
	linkClassic = "classic"
	linkLE      = "le"
	linkUnknown = "unknown"
)

type linkInfo struct {
	transport string
	at        time.Time
}

var links = struct {
	sync.Mutex
	byAddress map[string]linkInfo
	lastLE    time.Time
	lastATT   linkInfo
}{byAddress: make(map[string]linkInfo)}

// ATT traffic seen by the passive monitor; covers a link that was already up
// when the helper started (no connection event to match).
func noteATT(transport string) {
	links.Lock()
	links.lastATT = linkInfo{transport, time.Now()}
	links.Unlock()
}

func connectionTransport(packet []byte) (address, transport string, ok bool) {
	if len(packet) < 3 || packet[0] != 4 || len(packet) != 3+int(packet[2]) {
		return "", "", false
	}
	switch {
	case packet[1] == 3 && len(packet) == 14 && packet[3] == 0:
		return hciAddress(packet[6:12]), linkClassic, true
	case packet[1] == 0x3e && len(packet) >= 15 && packet[4] == 0 && ((packet[3] == 1 && len(packet) == 22) || (packet[3] == 0x0a && len(packet) == 34)):
		return hciAddress(packet[9:15]), linkLE, true
	}
	return "", "", false
}
func noteLink(address, transport string) {
	links.Lock()
	now := time.Now()
	links.byAddress[strings.ToUpper(address)] = linkInfo{transport, now}
	if transport == linkLE {
		links.lastLE = now
	}
	links.Unlock()
}

// The controller connection event for this peer since the given time. An LE
// peer using a resolvable private address does not match its identity address,
// so a recent LE connection without an address match also counts as LE.
func linkTransport(address string, since time.Time) string {
	links.Lock()
	defer links.Unlock()
	if info, ok := links.byAddress[strings.ToUpper(address)]; ok && !info.at.Before(since) {
		return info.transport
	}
	if !links.lastLE.Before(since) && !links.lastLE.IsZero() {
		return linkLE
	}
	if !links.lastATT.at.IsZero() && !links.lastATT.at.Before(since) {
		return links.lastATT.transport
	}
	return linkUnknown
}
func hciAddress(address []byte) string {
	return fmt.Sprintf("%02X:%02X:%02X:%02X:%02X:%02X", address[5], address[4], address[3], address[2], address[1], address[0])
}
