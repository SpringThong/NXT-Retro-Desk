// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"fmt"
	"github.com/godbus/dbus/v5"
	"log"
	"sync"
	"time"
)

type agent struct {
	mu     sync.Mutex
	until  time.Time
	owner  string
	target dbus.ObjectPath
	answer chan bool
	serial uint64
}

func rejected() *dbus.Error {
	return dbus.NewError("org.bluez.Error.Rejected", []interface{}{"Pairing was not confirmed on Brick"})
}
func (p *agent) ask(s dbus.Sender, path dbus.ObjectPath, code string) *dbus.Error {
	log.Printf("PAIR confirmation requested peer=%s code_present=%t", path, code != "")
	p.mu.Lock()
	if string(s) != p.owner || !time.Now().Before(p.until) || p.answer != nil || (p.target != "" && p.target != path) {
		p.mu.Unlock()
		return rejected()
	}
	ch := make(chan bool, 1)
	p.answer = ch
	p.serial++
	token := p.serial
	p.mu.Unlock()
	emit(msg{"t": "prompt", "code": code, "token": token})
	ok := false
	select {
	case ok = <-ch:
	case <-time.After(25 * time.Second):
	}
	p.mu.Lock()
	p.answer = nil
	if ok {
		p.target = path
	}
	p.mu.Unlock()
	log.Printf("PAIR confirmation completed peer=%s accepted=%t", path, ok)
	emit(msg{"t": "prompt_end", "token": token})
	if !ok {
		return rejected()
	}
	return nil
}
func (p *agent) RequestConfirmation(s dbus.Sender, d dbus.ObjectPath, k uint32) *dbus.Error {
	return p.ask(s, d, fmt.Sprintf("%06d", k))
}
func (p *agent) RequestAuthorization(s dbus.Sender, d dbus.ObjectPath) *dbus.Error {
	return p.ask(s, d, "")
}
func (p *agent) AuthorizeService(s dbus.Sender, d dbus.ObjectPath, uuid string) *dbus.Error {
	p.mu.Lock()
	defer p.mu.Unlock()
	if string(s) == p.owner && p.target == d && (uuid == ancsUUID || uuid == amsUUID) && time.Now().Before(p.until) {
		return nil
	}
	return rejected()
}
func (p *agent) Cancel(s dbus.Sender) *dbus.Error {
	p.mu.Lock()
	defer p.mu.Unlock()
	if string(s) != p.owner {
		return rejected()
	}
	if p.answer != nil {
		select {
		case p.answer <- false:
		default:
		}
	}
	return nil
}
func (p *agent) Release(s dbus.Sender) *dbus.Error { return p.Cancel(s) }
func (p *agent) respond(token uint64, yes bool) {
	p.mu.Lock()
	defer p.mu.Unlock()
	if p.answer != nil && token == p.serial {
		select {
		case p.answer <- yes:
		default:
		}
	}
}
func (p *agent) candidate() dbus.ObjectPath { p.mu.Lock(); defer p.mu.Unlock(); return p.target }
