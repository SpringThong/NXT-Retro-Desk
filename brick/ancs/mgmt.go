// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"encoding/binary"
	"fmt"
	"log"
	"os"
	"time"

	"golang.org/x/sys/unix"
)

// Pairing over LE. When the Brick is also visible over Classic, the iPhone
// pairs with "Brick Pro NX-Redux" over BR/EDR, and that bond never receives
// iOS notification-sharing authorization (field logs since 05/12: only the
// pre-existing ANCS list, Control Point and AMS writes left unanswered). During
// the X pairing window only, BR/EDR is turned off so the iPhone can only see and
// pair with the LE "NXT Desk Test". BR/EDR is restored after ANCS subscribes,
// when the window ends, or when the helper stops.
const (
	mgmtChannelControl = 3
	mgmtIndexNone      = 0xffff
	mgmtOpReadInfo     = 0x0004
	mgmtOpSetPowered   = 0x0005
	mgmtOpSetBREDR     = 0x002a
	mgmtEvCmdComplete  = 0x0001
	mgmtEvCmdStatus    = 0x0002
	mgmtSettingPowered = 1 << 0
	mgmtSettingBREDR   = 1 << 7
)

type mgmtRunner func(index, opcode uint16, params []byte) (byte, []byte, error)

func mgmtCommand(index, opcode uint16, params []byte) (byte, []byte, error) {
	fd, err := unix.Socket(unix.AF_BLUETOOTH, unix.SOCK_RAW|unix.SOCK_CLOEXEC|unix.SOCK_NONBLOCK, unix.BTPROTO_HCI)
	if err != nil {
		return 0, nil, err
	}
	defer unix.Close(fd)
	if err = unix.Bind(fd, &unix.SockaddrHCI{Dev: mgmtIndexNone, Channel: mgmtChannelControl}); err != nil {
		return 0, nil, err
	}
	packet := make([]byte, 6+len(params))
	binary.LittleEndian.PutUint16(packet[0:], opcode)
	binary.LittleEndian.PutUint16(packet[2:], index)
	binary.LittleEndian.PutUint16(packet[4:], uint16(len(params)))
	copy(packet[6:], params)
	if _, err = unix.Write(fd, packet); err != nil {
		return 0, nil, err
	}
	deadline := time.Now().Add(3 * time.Second)
	buffer := make([]byte, 1024)
	for {
		wait := time.Until(deadline)
		if wait <= 0 {
			return 0, nil, fmt.Errorf("mgmt 0x%04x timeout", opcode)
		}
		fds := []unix.PollFd{{Fd: int32(fd), Events: unix.POLLIN}}
		if _, err = unix.Poll(fds, int(wait/time.Millisecond)+1); err != nil && err != unix.EINTR {
			return 0, nil, err
		}
		n, err := unix.Read(fd, buffer)
		if err == unix.EAGAIN || err == unix.EINTR {
			continue
		}
		if err != nil {
			return 0, nil, err
		}
		if status, data, ok := mgmtReply(buffer[:n], index, opcode); ok {
			return status, data, nil
		}
	}
}

func mgmtReply(b []byte, index, opcode uint16) (byte, []byte, bool) {
	if len(b) < 9 || binary.LittleEndian.Uint16(b[2:]) != index || int(binary.LittleEndian.Uint16(b[4:])) != len(b)-6 {
		return 0, nil, false
	}
	event := binary.LittleEndian.Uint16(b[0:])
	if (event != mgmtEvCmdComplete && event != mgmtEvCmdStatus) || binary.LittleEndian.Uint16(b[6:]) != opcode {
		return 0, nil, false
	}
	return b[8], b[9:], true
}

func mgmtSettings(run mgmtRunner, index uint16) (uint32, error) {
	status, data, err := run(index, mgmtOpReadInfo, nil)
	if err != nil {
		return 0, err
	}
	if status != 0 || len(data) < 17 {
		return 0, fmt.Errorf("read info status=0x%02x", status)
	}
	return binary.LittleEndian.Uint32(data[13:17]), nil
}

func mgmtSet(run mgmtRunner, index, opcode uint16, on bool) error {
	value := byte(0)
	if on {
		value = 1
	}
	status, _, err := run(index, opcode, []byte{value})
	if err != nil {
		return err
	}
	if status != 0 {
		return fmt.Errorf("mgmt 0x%04x=%t status=0x%02x", opcode, on, status)
	}
	return nil
}

// Turning BR/EDR off is accepted only while the controller is powered off.
// Turning it back on works while powered, which keeps an LE link up; fall back
// to a power cycle if the kernel refuses.
func mgmtSetBREDR(run mgmtRunner, index uint16, settings uint32, on bool) error {
	powered := settings&mgmtSettingPowered != 0
	if on && powered {
		if err := mgmtSet(run, index, mgmtOpSetBREDR, true); err == nil {
			return nil
		} else {
			log.Printf("PAIR_LE BR/EDR on while powered refused (%v) · power cycling", err)
		}
	}
	if powered {
		if err := mgmtSet(run, index, mgmtOpSetPowered, false); err != nil {
			return err
		}
	}
	err := mgmtSet(run, index, mgmtOpSetBREDR, on)
	if powered {
		if perr := mgmtSet(run, index, mgmtOpSetPowered, true); err == nil {
			err = perr
		}
	}
	return err
}

type pairRadio struct {
	run        mgmtRunner
	controller int
	bredrOff   bool
	// File present while BR/EDR is off because of us, so a crashed helper's
	// next start can give Classic back.
	marker string
}

// Turn BR/EDR off for the pairing window. Returns true if the adapter cycled.
func (p *pairRadio) leOnly() bool {
	if p.run == nil || p.controller < 0 || p.bredrOff {
		return false
	}
	index := uint16(p.controller)
	settings, err := mgmtSettings(p.run, index)
	if err != nil {
		log.Printf("PAIR_LE read settings failed: %v", err)
		return false
	}
	if settings&mgmtSettingBREDR == 0 {
		log.Printf("PAIR_LE controller already LE only")
		return false
	}
	if p.marker != "" {
		os.WriteFile(p.marker, []byte(fmt.Sprintf("hci%d\n", p.controller)), 0600)
	}
	if err = mgmtSetBREDR(p.run, index, settings, false); err != nil {
		log.Printf("PAIR_LE BR/EDR off failed: %v", err)
		if p.marker != "" {
			os.Remove(p.marker)
		}
		return true
	}
	p.bredrOff = true
	log.Printf("PAIR_LE BR/EDR off for pairing window")
	return true
}

// Give Classic back (headphones, pads, normal Bluetooth) once pairing is over.
func (p *pairRadio) restore(reason string) {
	if p.run == nil || p.controller < 0 || !p.bredrOff {
		return
	}
	index := uint16(p.controller)
	settings, err := mgmtSettings(p.run, index)
	if err == nil {
		err = mgmtSetBREDR(p.run, index, settings, true)
	}
	if err != nil {
		log.Printf("PAIR_LE BR/EDR restore failed reason=%s: %v", reason, err)
		return
	}
	p.bredrOff = false
	if p.marker != "" {
		os.Remove(p.marker)
	}
	log.Printf("PAIR_LE BR/EDR restored reason=%s", reason)
}

// Called at start: if the marker says we left BR/EDR off, turn it back on.
func (p *pairRadio) recover() {
	if p.marker == "" {
		return
	}
	b, err := os.ReadFile(p.marker)
	if err != nil {
		return
	}
	var idx int
	if _, err := fmt.Sscanf(string(b), "hci%d", &idx); err != nil || idx < 0 || idx > 64 {
		os.Remove(p.marker)
		return
	}
	saved := p.controller
	p.controller, p.bredrOff = idx, true
	p.restore("left off by an earlier helper")
	if p.bredrOff { // could not restore now; keep the marker for the next start
		p.bredrOff = false
	}
	p.controller = saved
}
