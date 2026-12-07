// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"github.com/godbus/dbus/v5"
	"github.com/godbus/dbus/v5/prop"
	"golang.org/x/sys/unix"
	"log"
	"os"
	"os/signal"
	"path/filepath"
	"strings"
	"syscall"
	"time"
)

const (
	ancsUUID  = "7905f431-b5ce-4e99-a40f-4b1e122d00d0"
	nsUUID    = "9fbf120d-6301-42d9-8c58-25e699a21dbd"
	dsUUID    = "22eac6e9-24d6-4bb5-be44-b36ace7c7bfb"
	cpUUID    = "69d1d8f3-45e1-49a8-9821-9bbdfdaad9d9"
	bluez     = "org.bluez"
	devIface  = bluez + ".Device1"
	chars     = bluez + ".GattCharacteristic1"
	advIface  = bluez + ".LEAdvertisement1"
	manager   = bluez + ".LEAdvertisingManager1"
	agents    = bluez + ".AgentManager1"
	props     = "org.freedesktop.DBus.Properties"
	objects   = "org.freedesktop.DBus.ObjectManager"
	adPath    = dbus.ObjectPath("/vn/nxtretro/desk/ad")
	agentPath = dbus.ObjectPath("/vn/nxtretro/desk/agent")
	// Name shown in nRF Connect while pairing. iOS Settings never lists a
	// BLE-only accessory, so the first pairing starts from a scanner app.
	advName     = "NXT Desk"
	helperBuild = "2.1-21000"
)

type msg map[string]interface{}

func emit(m msg) { b, _ := json.Marshal(m); fmt.Fprintln(os.Stdout, string(b)) }

type objectMap map[dbus.ObjectPath]map[string]map[string]dbus.Variant
type adv struct{ released chan struct{} }

func (a adv) Release() *dbus.Error {
	select {
	case a.released <- struct{}{}:
	default:
	}
	return nil
}

// CLOCK_BOOTTIME includes suspend. CLOCK_MONOTONIC excludes it.
func suspendedFor() time.Duration {
	var b, m unix.Timespec
	if unix.ClockGettime(unix.CLOCK_BOOTTIME, &b) != nil || unix.ClockGettime(unix.CLOCK_MONOTONIC, &m) != nil {
		return 0
	}
	return time.Duration(b.Nano() - m.Nano())
}

type reader struct {
	icons         chan iconJob
	released      chan struct{}
	commands      chan mediaCommand
	actions       chan ancsAction
	battery       int
	batteryAt     time.Time
	music         ams
	names         map[string]string
	lookupID      string
	pendingDetail msg

	initiallyConnected                                  map[dbus.ObjectPath]bool
	bus                                                 *dbus.Conn
	pairing                                             *agent
	radio                                               *pairRadio
	covers                                              chan coverJob
	forgetCh                                            chan struct{}
	linkSince                                           time.Time
	classic, forgotten                                  bool
	lastCover                                           string
	data                                                string
	adapter, device, ns, ds, cp                         dbus.ObjectPath
	saved                                               string
	registered, changedPairable, advertised, subscribed bool
	queue                                               []event
	current                                             *event
	canceled                                            bool
	fragment                                            []byte
	deadline, retry                                     time.Time
	session                                             int64
	raw, complete                                       int
	last                                                string
}

func (r *reader) call(p dbus.ObjectPath, m string, args ...interface{}) *dbus.Call {
	timeout := 6 * time.Second
	if m == chars+".StartNotify" {
		timeout = 35 * time.Second
	}
	ctx, cancel := context.WithTimeout(context.Background(), timeout)
	defer cancel()
	return r.bus.Object(bluez, p).CallWithContext(ctx, m, 0, args...)
}
func (r *reader) state(s string) {
	line := fmt.Sprintf("%s|%t|%d|%d", s, r.subscribed, r.raw, r.complete)
	if line == r.last {
		return
	}
	r.last = line
	log.Printf("%s [events=%d details=%d]", s, r.raw, r.complete)
	emit(msg{"t": "state", "text": s, "on": r.subscribed, "raw": r.raw, "complete": r.complete})
}
func (r *reader) reset() {
	r.battery, r.batteryAt = -1, time.Time{}
	if r.device != "" || r.subscribed {
		emit(msg{"t": "disconnect"})
	}
	r.music.clear()
	r.lookupID = ""
	r.pendingDetail = nil
	r.retry = time.Time{}
	r.device = ""
	r.ns = ""
	r.ds = ""
	r.cp = ""
	r.subscribed = false
	r.current = nil
	r.queue = nil
	r.fragment = nil
	r.canceled = false
	r.raw = 0
	r.complete = 0
	r.classic = false
	r.lastCover = ""
}
func (r *reader) releaseAgent() {
	if r.registered {
		r.call("/org/bluez", agents+".UnregisterAgent", agentPath)
		r.registered = false
	}
	if r.changedPairable {
		r.call(r.adapter, props+".Set", bluez+".Adapter1", "Pairable", dbus.MakeVariant(false))
		r.changedPairable = false
	}
}
func (r *reader) start(pair bool) error {
	var o objectMap
	if err := r.call("/", objects+".GetManagedObjects").Store(&o); err != nil {
		return fmt.Errorf("BlueZ / system bus: %w", err)
	}
	r.initiallyConnected = make(map[dbus.ObjectPath]bool)
	for path, interfaces := range o {
		if interfaces[devIface]["Connected"].Value() == true {
			r.initiallyConnected[path] = true
		}
	}
	for p, i := range o {
		if _, ok := i[manager]; ok {
			r.adapter = p
			break
		}
	}
	if r.adapter == "" {
		return fmt.Errorf("Bluetooth của Brick chưa bật. Bật Bluetooth trong menu máy, rồi thử lại")
	}
	if pair {
		r.forgetPhones(o, false)
	}
	if pair && r.radio != nil {
		if _, err := fmt.Sscanf(filepath.Base(string(r.adapter)), "hci%d", &r.radio.controller); err != nil {
			r.radio.controller = -1
		}
		if r.radio.leOnly() {
			// Let bluetoothd finish the power cycle before registering again.
			time.Sleep(1500 * time.Millisecond)
		}
		emit(msg{"t": "pair_window", "on": true})
	}
	adapter := o[r.adapter][bluez+".Adapter1"]
	log.Printf("Adapter %s: Powered=%v Pairable=%v SupportedInstances=%v", r.adapter, adapter["Powered"].Value(), adapter["Pairable"].Value(), o[r.adapter][manager]["SupportedInstances"].Value())
	if adapter["Powered"].Value() != true {
		if !pair {
			return fmt.Errorf("Bluetooth trên Brick đang tắt · chờ ROM bật lại")
		}
		if err := r.call(r.adapter, props+".Set", bluez+".Adapter1", "Powered", dbus.MakeVariant(true)).Err; err != nil {
			return err
		}
	}
	p := r.pairing
	if pair {
		p.until = time.Now().Add(3 * time.Minute)
		if err := r.bus.BusObject().Call("org.freedesktop.DBus.GetNameOwner", 0, bluez).Store(&p.owner); err != nil {
			return err
		}
		if err := r.bus.Export(p, agentPath, bluez+".Agent1"); err != nil {
			return err
		}
		if err := r.call("/org/bluez", agents+".RegisterAgent", agentPath, "DisplayYesNo").Err; err != nil {
			return err
		}
		r.registered = true
		if err := r.call("/org/bluez", agents+".RequestDefaultAgent", agentPath).Err; err != nil {
			return err
		}
		if adapter["Pairable"].Value() != true {
			if err := r.call(r.adapter, props+".Set", bluez+".Adapter1", "Pairable", dbus.MakeVariant(true)).Err; err != nil {
				return err
			}
			r.changedPairable = true
		}
	}
	if err := r.bus.Export(adv{r.released}, adPath, advIface); err != nil {
		return err
	}
	_, err := prop.Export(r.bus, adPath, prop.Map{advIface: {"Type": {Value: "peripheral"}, "LocalName": {Value: advName}, "Appearance": {Value: uint16(0xc2)}, "SolicitUUIDs": {Value: []string{ancsUUID}}, "Discoverable": {Value: pair}}})
	if err != nil {
		return err
	}
	if err := r.call(r.adapter, manager+".RegisterAdvertisement", adPath, map[string]dbus.Variant{}).Err; err != nil {
		return fmt.Errorf("quảng bá BLE: %w", err)
	}
	r.advertised = true
	return nil
}
func (r *reader) discover() error {
	var o objectMap
	if err := r.call("/", objects+".GetManagedObjects").Store(&o); err != nil {
		return err
	}
	if _, ok := o[r.adapter][manager]; !ok {
		return fmt.Errorf("Bluetooth adapter unavailable")
	}
	if o[r.adapter][bluez+".Adapter1"]["Powered"].Value() == false {
		if r.device != "" {
			r.reset()
		}
		r.state("Bluetooth trên Brick đang tắt · chờ ROM bật lại")
		return nil
	}
	if !r.advertised {
		err := r.call(r.adapter, manager+".RegisterAdvertisement", adPath, map[string]dbus.Variant{}).Err
		var blueErr dbus.Error
		if err != nil && !(errors.As(err, &blueErr) && blueErr.Name == bluez+".Error.AlreadyExists") {
			r.state("Đang khôi phục quảng bá BLE · " + err.Error())
			return nil
		}
		r.advertised = true
		log.Printf("BLE advertising restored")
	}
	selected := dbus.ObjectPath("")
	var paired, resolved bool
	for path, ifaces := range o {
		d := ifaces[devIface]
		if d == nil || d["Connected"].Value() != true || d["Adapter"].Value() != r.adapter {
			continue
		}
		addr, _ := d["Address"].Value().(string)
		uuids, _ := d["UUIDs"].Value().([]string)
		offers := false
		for _, u := range uuids {
			if strings.EqualFold(u, ancsUUID) {
				offers = true
			}
		}
		// iOS may expose ANCS only after encryption. Bootstrap an incoming
		// unbonded LE peer only in the user-initiated pairing window.
		freshLE := !r.initiallyConnected[path] && d["Paired"].Value() != true && d["AddressType"].Value() == "random"
		approved := path == r.pairing.candidate()
		known := r.saved != "" && strings.EqualFold(addr, r.saved)
		// In the pairing window accept a new LE iPhone even if an older
		// (Classic) bond is saved: the LE bond replaces it.
		if known || (r.registered && (approved || offers || freshLE)) {
			selected = path
			paired = d["Paired"].Value() == true
			resolved = d["ServicesResolved"].Value() == true
			break
		}
	}
	if selected == "" {
		if r.device != "" {
			r.reset()
		}
		if r.registered {
			r.state("Đang chờ iPhone · mở nRF Connect › SCAN › " + advName + " › CONNECT")
		} else {
			r.state("Đang chờ iPhone nối lại · mở khóa iPhone ở gần Brick")
		}
		return nil
	}
	if r.device != selected {
		r.reset()
		r.device = selected
		r.linkSince = time.Now().Add(-10 * time.Second)
		d := o[selected][devIface]
		log.Printf("BLE link connected; RSSI=%v address=%v type=%v paired=%v", d["RSSI"].Value(), d["Address"].Value(), d["AddressType"].Value(), d["Paired"].Value())
	}
	if !paired {
		r.state("Đã nối BLE · xác nhận ghép đôi trên hai máy")
		if r.registered && time.Now().After(r.retry) {
			r.retry = time.Now().Add(35 * time.Second)
			ctx, cancel := context.WithTimeout(context.Background(), 30*time.Second)
			peer := r.bus.Object(bluez, selected)
			go func() { defer cancel(); peer.CallWithContext(ctx, devIface+".Pair", 0) }()
		}
		return nil
	}
	if !resolved {
		if !r.subscribed {
			r.state("Đã nối · đang tìm dịch vụ iPhone")
		}
		return nil
	}
	// Over Classic (BR/EDR) iOS answers only the ANCS subscription and the old
	// notification list; content, new notifications and AMS stay silent until
	// the ATT timeout drops the link. Do not ask; tell the user to re-pair.
	if r.transport(o, selected) == linkClassic {
		if !r.classic {
			r.classic = true
			log.Printf("LINK classic: iPhone reached the Brick over BR/EDR · not subscribing")
			emit(msg{"t": "classic", "text": "iPhone đang nối qua Bluetooth thường · vào Kết nối › iPhone để ghép lại qua BLE"})
		}
		r.state("iPhone nối qua Bluetooth thường · cần ghép lại qua BLE")
		return nil
	}
	var ns, ds, cp dbus.ObjectPath
	for path, ifaces := range o {
		c := ifaces[chars]
		service, _ := c["Service"].Value().(dbus.ObjectPath)
		g := o[service][bluez+".GattService1"]
		if g["Device"].Value() != selected || g["UUID"].Value() != ancsUUID {
			continue
		}
		switch c["UUID"].Value() {
		case nsUUID:
			ns = path
		case dsUUID:
			ds = path
		case cpUUID:
			cp = path
		}
	}
	if ns == "" || ds == "" || cp == "" {
		r.discoverMusic(o, selected)
		if r.subscribed {
			r.clearNotifications(o)
		}
		r.state("Đã nối BLE · chờ iOS công bố ANCS")
		return nil
	}
	if r.subscribed && ns == r.ns && ds == r.ds && cp == r.cp && o[ns][chars]["Notifying"].Value() != false && o[ds][chars]["Notifying"].Value() != false {
		r.discoverMusic(o, selected)
		return nil
	}
	if r.subscribed {
		r.clearNotifications(o)
	}
	if time.Now().Before(r.retry) && r.ns != "" {
		return nil
	}
	r.ns = ns
	r.ds = ds
	r.cp = cp
	r.subscribed = false
	r.state("Đã thấy ANCS · cho phép chia sẻ trên iPhone")
	for _, p := range []dbus.ObjectPath{ds, ns} {
		if err := r.call(p, chars+".StartNotify").Err; err != nil && !alreadyNotifying(err) {
			// BlueZ refcounts subscriptions per connection. Release ours before retry.
			if p == ns {
				r.call(ds, chars+".StopNotify")
			}
			r.state("Chưa đăng ký được ANCS · " + err.Error())
			r.retry = time.Now().Add(5 * time.Second)
			return nil
		}
	}
	r.subscribed = true
	r.session = time.Now().UnixNano()
	r.raw = 0
	r.complete = 0
	r.current = nil
	r.queue = nil
	r.fragment = nil
	addr, _ := o[selected][devIface]["Address"].Value().(string)
	if addr != "" {
		name := filepath.Join(r.data, "iphone-bond")
		if err := os.WriteFile(name+".tmp", []byte(addr), 0600); err == nil && os.Rename(name+".tmp", name) == nil {
			r.saved = addr
		}
	}
	wasPairing := r.registered
	r.releaseAgent()
	r.state("Đã kết nối qua Bluetooth LE · chờ thông báo mới")
	if wasPairing {
		emit(msg{"t": "paired", "address": addr})
		emit(msg{"t": "pair_window", "on": false})
	}
	if r.radio != nil && r.radio.bredrOff {
		// Paired over LE: give Classic back for pads and headsets. Enabling
		// BR/EDR does not need a power cycle, so the LE link stays up.
		r.radio.restore("paired")
	}
	r.discoverMusic(o, selected)
	return nil
}
func (r *reader) clearNotifications(o objectMap) {
	for _, path := range []dbus.ObjectPath{r.ns, r.ds} {
		if o[path][chars]["Notifying"].Value() == true {
			r.call(path, chars+".StopNotify")
		}
	}
	r.ns = ""
	r.ds = ""
	r.cp = ""
	r.subscribed = false
	r.current = nil
	r.fragment = nil
	r.queue = nil
	r.lookupID = ""
	r.pendingDetail = nil
	r.retry = time.Time{}
	emit(msg{"t": "ancs_reset"})
}
func (r *reader) id(e event) string { return fmt.Sprintf("%x-%08x", r.session, e.UID) }
func (r *reader) next() {
	for r.current == nil && len(r.queue) > 0 {
		e := r.queue[0]
		r.queue = r.queue[1:]
		r.current = &e
		r.fragment = nil
		r.canceled = false
		r.deadline = time.Now().Add(5 * time.Second)
		if err := r.call(r.cp, chars+".WriteValue", attributesRequest(e.UID), map[string]dbus.Variant{"type": dbus.MakeVariant("request")}).Err; err == nil {
			return
		} else {
			r.state("Không đọc được nội dung · " + err.Error())
			r.current = nil
		}
	}
}
func (r *reader) notification(e event) {
	log.Printf("ANCS event uid=%08x kind=%d flags=0x%02x category=%d", e.UID, e.Kind, e.Flags, e.Category)
	r.raw++
	r.state("Đã nhận sự kiện từ iPhone")
	if e.Kind == 2 {
		keep := r.queue[:0]
		for _, q := range r.queue {
			if q.UID != e.UID {
				keep = append(keep, q)
			}
		}
		r.queue = keep
		if r.current != nil && r.current.UID == e.UID {
			r.canceled = true
		}
		emit(msg{"t": "removed", "id": r.id(e)})
		return
	}
	// Pre-existing notifications don't ring again when reconnecting.
	if e.Flags&4 != 0 {
		return
	}
	if e.Category == 1 && e.Kind == 0 {
		emit(msg{"t": "ring", "id": r.id(e), "flags": e.Flags})
	}
	for i := range r.queue {
		if r.queue[i].UID == e.UID {
			r.queue[i] = e
			return
		}
	}
	if len(r.queue) >= 256 {
		r.state("Hàng đợi đầy · bỏ một sự kiện")
		return
	}
	r.queue = append(r.queue, e)
	r.next()
}
func (r *reader) detail(b []byte) {
	if r.current == nil {
		return
	}
	r.fragment = append(r.fragment, b...)
	if r.lookupID != "" {
		r.finishLookup(false)
		return
	}
	e := *r.current
	a, ready, err := attributes(e.UID, r.fragment)
	if err == nil && !ready {
		return
	}
	if err != nil {
		r.state("Phản hồi ANCS không hợp lệ")
	} else if !r.canceled {
		r.complete++
		label, from, body := displayNotification(e.Category, a)
		m := msg{"t": "detail", "id": r.id(e), "category": e.Category, "flags": e.Flags, "kind": e.Kind, "app": label, "from": from, "body": body}
		if m["app"] == "Ứng dụng" {
			m["bundle"] = a[0]
		}
		if m["app"] == "Ứng dụng" && a[0] != "" && len(a[0]) <= 255 {
			if name := r.names[a[0]]; name != "" {
				m["app"] = name
			} else if err := r.call(r.cp, chars+".WriteValue", append(append([]byte{1}, []byte(a[0])...), 0, 0), map[string]dbus.Variant{"type": dbus.MakeVariant("request")}).Err; err == nil {
				r.lookupID = a[0]
				r.pendingDetail = m
				r.fragment = nil
				r.deadline = time.Now().Add(2 * time.Second)
				return
			}
		}
		r.publishDetail(m)
		r.state("Đang nhận thông báo iPhone")
	}
	r.current = nil
	r.fragment = nil
	r.next()
}
func (r *reader) run(ctx context.Context, pair bool) error {
	c := r.bus
	signals := make(chan *dbus.Signal, 256)
	c.Signal(signals)
	defer c.RemoveSignal(signals)
	if err := c.AddMatchSignal(dbus.WithMatchSender(bluez), dbus.WithMatchInterface(props), dbus.WithMatchMember("PropertiesChanged")); err != nil {
		return err
	}
	defer func() {
		r.releaseAgent()
		if r.advertised {
			r.call(r.adapter, manager+".UnregisterAdvertisement", adPath)
		}
	}()
	if err := c.AddMatchSignal(dbus.WithMatchInterface("org.freedesktop.DBus"), dbus.WithMatchMember("NameOwnerChanged"), dbus.WithMatchArg(0, bluez)); err != nil {
		return err
	}
	_ = c.AddMatchSignal(dbus.WithMatchSender(bluez), dbus.WithMatchInterface(devIface), dbus.WithMatchMember("Disconnected"))
	if err := r.start(pair); err != nil {
		return err
	}
	// Passive log only: read-only HCI event and monitor sockets, no commands sent.
	var controller int
	if _, err := fmt.Sscanf(filepath.Base(string(r.adapter)), "hci%d", &controller); err == nil && controller >= 0 && controller < 65535 {
		watch, cancel := context.WithCancel(ctx)
		defer cancel()
		go observeDisconnects(watch, uint16(controller))
		go observeATT(watch, uint16(controller))
	}
	ticker := time.NewTicker(time.Second)
	defer ticker.Stop()
	sleepTime := suspendedFor()
	var failures int
	var poll time.Time
	for {
		select {
		case <-r.released:
			r.advertised = false
			poll = time.Time{}
			log.Printf("BLE advertising released")
		case cmd := <-r.commands:
			r.commandMusic(cmd)
		case a := <-r.actions:
			r.perform(a)
		case <-r.forgetCh:
			var o objectMap
			if err := r.call("/", objects+".GetManagedObjects").Store(&o); err == nil {
				r.forgetPhones(o, true)
			}
			r.forgotten = true
			return nil
		case <-ctx.Done():
			return nil
		case <-c.Context().Done():
			return fmt.Errorf("Mất kết nối system bus")
		case s := <-signals:
			if s == nil {
				return fmt.Errorf("BlueZ đã ngắt")
			}
			if s.Name == "org.freedesktop.DBus.NameOwnerChanged" && len(s.Body) == 3 {
				log.Printf("BlueZ owner changed")
				return fmt.Errorf("BlueZ khởi động lại")
			}
			if s.Name == devIface+".Disconnected" && s.Path == r.device && len(s.Body) > 0 {
				log.Printf("BlueZ disconnect reason=%v", s.Body[0])
			}
			if len(s.Body) < 2 {
				continue
			}
			i, _ := s.Body[0].(string)
			p, _ := s.Body[1].(map[string]dbus.Variant)
			if s.Path == r.adapter && i == bluez+".Adapter1" {
				if powered, ok := p["Powered"].Value().(bool); ok {
					log.Printf("Adapter Powered=%t", powered)
					if !powered {
						r.advertised = false
						r.reset()
					}
					poll = time.Time{}
				}
			}
			if i == devIface {
				if _, ok := p["ServicesResolved"]; ok {
					poll = time.Time{}
				}
				if _, ok := p["Connected"]; ok {
					poll = time.Time{}
				}
			}
			if s.Path == r.device && i == devIface && p["Connected"].Value() == false {
				log.Printf("BLE link disconnected")
				r.reset()
				r.state("iPhone ngắt kết nối · chờ nối lại")
				poll = time.Time{}
			}
			if i != chars {
				continue
			}
			v, ok := p["Value"].Value().([]byte)
			if !ok {
				continue
			}
			if r.musicSignal(s.Path, v) {
				continue
			}
			if !r.subscribed {
				continue
			}
			if s.Path == r.ns {
				if e, ok := parseEvent(v); ok {
					r.notification(e)
				}
			} else if s.Path == r.ds {
				r.detail(v)
			}
		case <-ticker.C:
			now := time.Now()
			suspended := suspendedFor()
			if elapsed := suspended - sleepTime; elapsed > time.Second {
				log.Printf("System resumed after suspend=%s", elapsed.Round(time.Second))
				poll = time.Time{}
			}
			sleepTime = suspended
			if r.registered && now.After(r.pairing.until) {
				r.releaseAgent()
				if r.radio != nil {
					r.radio.restore("pairing window ended")
				}
				emit(msg{"t": "pair_window", "on": false})
				if r.saved == "" {
					return fmt.Errorf("Hết 3 phút chưa ghép được · bấm A để thử lại")
				}
			}
			if r.current != nil && now.After(r.deadline) {
				if r.lookupID != "" {
					r.finishLookup(true)
				} else {
					r.state("Hết thời gian chờ nội dung")
					r.current = nil
					r.fragment = nil
					r.next()
				}
			}
			if now.After(poll) {
				if err := r.discover(); err != nil {
					failures++
					log.Printf("BlueZ discovery retry %d: %v", failures, err)
					if failures >= 3 {
						return err
					}
					poll = now.Add(2 * time.Second)
					continue
				}
				failures = 0
				period := 2 * time.Second
				if r.subscribed {
					period = 8 * time.Second
				}
				poll = now.Add(period)
			}
			if r.subscribed && now.After(r.batteryAt) {
				r.batteryAt = now.Add(time.Minute)
				r.readBattery()
			}
		}
	}
}
func main() { runHelper(func() (*dbus.Conn, error) { return dbus.ConnectSystemBus() }) }

func runHelper(connect func() (*dbus.Conn, error)) {
	if len(os.Args) == 2 && os.Args[1] == "--version" {
		fmt.Println(helperBuild)
		return
	}
	if len(os.Args) != 3 {
		os.Exit(2)
	}
	if os.Args[2] == "restore" {
		// Desk start-up check: give Classic back if a pairing window was cut short.
		log.SetFlags(log.Ldate | log.Ltime | log.Lmicroseconds)
		(&pairRadio{run: mgmtCommand, controller: -1, marker: filepath.Join(os.Args[1], "bredr-off")}).recover()
		return
	}
	log.SetFlags(log.Ldate | log.Ltime | log.Lmicroseconds)
	log.Printf("NXT Desk iPhone helper %s start pid=%d mode=%s", helperBuild, os.Getpid(), os.Args[2])
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	p := &agent{}
	icons := make(chan iconJob, 24)
	go iconWorker(ctx, os.Args[1], icons)
	covers := make(chan coverJob, 4)
	go coverWorker(ctx, os.Args[1], covers)
	commands := make(chan mediaCommand, 4)
	actions := make(chan ancsAction, 4)
	forget := make(chan struct{}, 1)
	r := &reader{data: os.Args[1], icons: icons, covers: covers, forgetCh: forget, pairing: p, commands: commands, actions: actions, battery: -1, names: make(map[string]string)}
	r.radio = &pairRadio{run: mgmtCommand, controller: -1, marker: filepath.Join(os.Args[1], "bredr-off")}
	// A previous helper may have died inside a pairing window: give Classic back.
	r.radio.recover()
	defer r.radio.restore("helper stopped")
	if b, e := os.ReadFile(filepath.Join(r.data, "iphone-bond")); e == nil {
		r.saved = strings.TrimSpace(string(b))
	}
	// UI commands come only from the parent process. EOF also ends the helper.
	go func() {
		s := bufio.NewScanner(os.Stdin)
		for s.Scan() {
			var cmd mediaCommand
			if s.Text() == "forget" {
				select {
				case forget <- struct{}{}:
				default:
				}
				continue
			}
			var act ancsAction
			if _, e := fmt.Sscanf(s.Text(), "action %s %d", &act.id, &act.action); e == nil && (act.action == 0 || act.action == 1) {
				select {
				case actions <- act:
				default:
				}
				continue
			}
			if _, e := fmt.Sscanf(s.Text(), "media %s %d", &cmd.session, &cmd.button); e == nil && cmd.button >= 0 && cmd.button <= 15 {
				select {
				case commands <- cmd:
				default:
				}
				continue
			}
			var token uint64
			var choice int
			if _, e := fmt.Sscanf(s.Text(), "%d %d", &token, &choice); e == nil {
				p.respond(token, choice == 1)
			}
		}
		stop()
	}()
	lastSleep := suspendedFor()
	pair := os.Args[2] == "pair"
	for delay := time.Second; ctx.Err() == nil; {
		if elapsed := suspendedFor() - lastSleep; elapsed > time.Second {
			log.Printf("Resume before BLE recovery; suspended=%s", elapsed.Round(time.Second))
		}
		lastSleep = suspendedFor()
		r.released = make(chan struct{}, 1)
		r.adapter = ""
		r.advertised = false
		started := time.Now()
		var err error
		r.bus, err = connect()
		if err == nil {
			err = r.run(ctx, pair)
			r.bus.Close()
		}
		if r.forgotten {
			emit(msg{"t": "forgotten"})
			return
		}
		if ctx.Err() != nil || err == nil {
			return
		}
		r.reset()
		r.state("Bluetooth · " + err.Error())
		if r.saved == "" {
			r.radio.restore("helper exit")
			os.Exit(1)
		}
		pair = false
		if time.Since(started) > time.Minute {
			delay = time.Second
		}
		select {
		case <-ctx.Done():
			return
		case <-time.After(delay):
		}
		if delay < 16*time.Second {
			delay *= 2
		}
	}
}

func alreadyNotifying(err error) bool {
	return err != nil && strings.Contains(err.Error(), "Already notifying")
}

// Which bearer carries the iPhone link. Newer BlueZ exposes Bearer.LE1 /
// Bearer.BREDR1; otherwise the passive HCI and ATT monitors tell.
func (r *reader) transport(o objectMap, dev dbus.ObjectPath) string {
	if v := os.Getenv("NXT_ANCS_TEST_LINK"); v != "" {
		return v // integration tests: there is no HCI socket on the test bus
	}
	if b := o[dev][bluez+".Bearer.BREDR1"]; b != nil && b["Connected"].Value() == true {
		return linkClassic
	}
	if b := o[dev][bluez+".Bearer.LE1"]; b != nil && b["Connected"].Value() == true {
		return linkLE
	}
	addr, _ := o[dev][devIface]["Address"].Value().(string)
	return linkTransport(addr, r.linkSince)
}

// Remove stored iPhone bonds (the saved address and any bonded device that
// offers ANCS/AMS) so a new LE bond replaces an old Classic one. Pads and
// headsets do not offer these services and are left alone.
func (r *reader) forgetPhones(o objectMap, all bool) {
	for path, ifaces := range o {
		d := ifaces[devIface]
		if d == nil || d["Adapter"].Value() != r.adapter {
			continue
		}
		addr, _ := d["Address"].Value().(string)
		phone := r.saved != "" && strings.EqualFold(addr, r.saved)
		if uuids, ok := d["UUIDs"].Value().([]string); ok && d["Paired"].Value() == true {
			for _, u := range uuids {
				if strings.EqualFold(u, ancsUUID) || strings.EqualFold(u, amsUUID) {
					phone = true
				}
			}
		}
		if !phone {
			continue
		}
		err := r.call(r.adapter, bluez+".Adapter1.RemoveDevice", path).Err
		log.Printf("FORGET %s %s all=%t result=%v", path, addr, all, err)
	}
	os.Remove(filepath.Join(r.data, "iphone-bond"))
	r.saved = ""
}
