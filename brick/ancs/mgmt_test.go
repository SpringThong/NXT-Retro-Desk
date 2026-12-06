// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"encoding/binary"
	"os"
	"path/filepath"
	"testing"
)

// Fake controller: tracks powered/BR/EDR like the kernel (BR/EDR may only be
// turned off while powered off; turning it on works while powered).
type fakeCtl struct {
	settings uint32
	log      []string
}

func (f *fakeCtl) run(index, opcode uint16, params []byte) (byte, []byte, error) {
	switch opcode {
	case mgmtOpReadInfo:
		d := make([]byte, 280)
		binary.LittleEndian.PutUint32(d[13:], f.settings)
		return 0, d, nil
	case mgmtOpSetPowered:
		f.log = append(f.log, map[byte]string{0: "power off", 1: "power on"}[params[0]])
		if params[0] == 1 {
			f.settings |= mgmtSettingPowered
		} else {
			f.settings &^= mgmtSettingPowered
		}
	case mgmtOpSetBREDR:
		if params[0] == 0 && f.settings&mgmtSettingPowered != 0 {
			f.log = append(f.log, "bredr off refused")
			return 0x0b, nil, nil
		}
		f.log = append(f.log, map[byte]string{0: "bredr off", 1: "bredr on"}[params[0]])
		if params[0] == 1 {
			f.settings |= mgmtSettingBREDR
		} else {
			f.settings &^= mgmtSettingBREDR
		}
	}
	return 0, nil, nil
}

func TestPairWindowRestoresClassicWithoutPowerCycle(t *testing.T) {
	f := &fakeCtl{settings: mgmtSettingPowered | mgmtSettingBREDR}
	marker := filepath.Join(t.TempDir(), "bredr-off")
	p := &pairRadio{run: f.run, controller: 0, marker: marker}
	if !p.leOnly() || f.settings&mgmtSettingBREDR != 0 || f.settings&mgmtSettingPowered == 0 {
		t.Fatalf("LE only failed: %v", f.log)
	}
	if _, err := os.Stat(marker); err != nil {
		t.Fatal("marker missing while Classic is off")
	}
	f.log = nil
	p.restore("paired")
	if f.settings&mgmtSettingBREDR == 0 || len(f.log) != 1 || f.log[0] != "bredr on" {
		t.Fatalf("restore should enable BR/EDR while powered, got %v", f.log)
	}
	if _, err := os.Stat(marker); !os.IsNotExist(err) {
		t.Fatal("marker left behind")
	}
}

func TestRecoverAfterCrashedHelper(t *testing.T) {
	f := &fakeCtl{settings: mgmtSettingPowered} // Classic left off
	marker := filepath.Join(t.TempDir(), "bredr-off")
	os.WriteFile(marker, []byte("hci0\n"), 0600)
	p := &pairRadio{run: f.run, controller: -1, marker: marker}
	p.recover()
	if f.settings&mgmtSettingBREDR == 0 {
		t.Fatalf("Classic not restored: %v", f.log)
	}
	if _, err := os.Stat(marker); !os.IsNotExist(err) {
		t.Fatal("marker not cleared")
	}
	if p.controller != -1 || p.bredrOff {
		t.Fatal("recover must not leave state behind")
	}
}

func TestRecoverWithoutMarkerDoesNothing(t *testing.T) {
	f := &fakeCtl{settings: mgmtSettingPowered} // user's own LE-only setup
	p := &pairRadio{run: f.run, controller: -1, marker: filepath.Join(t.TempDir(), "bredr-off")}
	p.recover()
	if len(f.log) != 0 {
		t.Fatalf("touched the controller without a marker: %v", f.log)
	}
}
