// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"bufio"
	"bytes"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"github.com/godbus/dbus/v5"
	"os"
	"os/exec"
	"path/filepath"
	"reflect"
	"strings"
	"sync"
	"testing"
	"time"
)

const (
	ad    = dbus.ObjectPath("/org/bluez/hci0")
	phone = dbus.ObjectPath("/org/bluez/hci0/dev_AA_00_00_00_00_01")
	srv   = phone + "/service0001"
	np    = srv + "/char0002"
	dp    = srv + "/char0003"
	cp    = srv + "/char0004"
	ms    = phone + "/service0005"
	rc    = ms + "/char0006"
	eu    = ms + "/char0007"
)

func v(x interface{}) dbus.Variant { return dbus.MakeVariant(x) }

type mock struct {
	media                    bool
	missingNotify, resolving bool
	mediaWrites              chan []byte
	adCount                  int
	bus                      *dbus.Conn
	mu                       sync.Mutex
	peer                     string
	agent                    dbus.ObjectPath
	paired, connected        bool
	watch                    map[dbus.ObjectPath]bool
	regs                     []dbus.ObjectPath
	adProps                  map[string]dbus.Variant
	writes                   chan []byte
	removed                  []dbus.ObjectPath
}

func (m *mock) GetManagedObjects() (objectMap, *dbus.Error) {
	m.mu.Lock()
	defer m.mu.Unlock()
	x := objectMap{ad: {manager: {}, bluez + ".Adapter1": {"Powered": v(true), "Pairable": v(true)}}, phone: {devIface: {"Address": v("AA:00:00:00:00:01"), "Adapter": v(ad), "Connected": v(m.connected), "Paired": v(m.paired), "ServicesResolved": v(m.connected), "UUIDs": v([]string{ancsUUID})}, bluez + ".Battery1": {"Percentage": v(byte(64))}}}
	if !m.paired {
		x[phone][devIface]["AddressType"] = v("random")
		x[phone][devIface]["UUIDs"] = v([]string{})
		x[phone][devIface]["ServicesResolved"] = v(false)
		return x, nil
	}
	x[srv] = map[string]map[string]dbus.Variant{bluez + ".GattService1": {"UUID": v(ancsUUID), "Device": v(phone)}}
	for path, uuid := range map[dbus.ObjectPath]string{dp: dsUUID, cp: cpUUID, np: nsUUID} {
		x[path] = map[string]map[string]dbus.Variant{chars: {"UUID": v(uuid), "Service": v(srv), "Notifying": v(m.watch[path])}}
	}
	if m.resolving {
		x[phone][devIface]["ServicesResolved"] = v(false)
	}
	if m.missingNotify {
		delete(x[np][chars], "Notifying")
		delete(x[dp][chars], "Notifying")
	}
	if m.media {
		x[ms] = map[string]map[string]dbus.Variant{bluez + ".GattService1": {"UUID": v(amsUUID), "Device": v(phone)}}
		for path, id := range map[dbus.ObjectPath]string{rc: rcUUID, eu: euUUID} {
			x[path] = map[string]map[string]dbus.Variant{chars: {"UUID": v(id), "Service": v(ms), "Notifying": v(m.watch[path])}}
		}
	}
	return x, nil
}
func (m *mock) RegisterAgent(s dbus.Sender, path dbus.ObjectPath, cap string) *dbus.Error {
	m.mu.Lock()
	m.peer = string(s)
	m.agent = path
	m.mu.Unlock()
	return nil
}
func (m *mock) RequestDefaultAgent(dbus.ObjectPath) *dbus.Error { return nil }
func (m *mock) UnregisterAgent(dbus.ObjectPath) *dbus.Error     { return nil }
func (m *mock) RegisterAdvertisement(s dbus.Sender, path dbus.ObjectPath, _ map[string]dbus.Variant) *dbus.Error {
	var fields map[string]dbus.Variant
	if e := m.bus.Object(string(s), path).Call(props+".GetAll", 0, advIface).Store(&fields); e != nil {
		return dbus.MakeFailedError(e)
	}
	m.mu.Lock()
	m.adCount++
	m.adProps = fields
	m.connected = true
	m.mu.Unlock()
	return nil
}
func (m *mock) UnregisterAdvertisement(dbus.ObjectPath) *dbus.Error { return nil }
func (m *mock) Pair() *dbus.Error {
	m.mu.Lock()
	peer, path := m.peer, m.agent
	m.mu.Unlock()
	if e := m.bus.Object(peer, path).Call(bluez+".Agent1.RequestConfirmation", 0, phone, uint32(12938)).Err; e != nil {
		return dbus.MakeFailedError(e)
	}
	m.mu.Lock()
	m.paired = true
	m.mu.Unlock()
	return nil
}

type characteristic struct {
	m *mock
	p dbus.ObjectPath
}

func (c characteristic) StartNotify() *dbus.Error {
	c.m.mu.Lock()
	defer c.m.mu.Unlock()
	c.m.regs = append(c.m.regs, c.p)
	c.m.watch[c.p] = true
	return nil
}
func (c characteristic) StopNotify() *dbus.Error {
	c.m.mu.Lock()
	defer c.m.mu.Unlock()
	c.m.watch[c.p] = false
	return nil
}
func (c characteristic) WriteValue(b []byte, _ map[string]dbus.Variant) *dbus.Error {
	if c.p == rc || c.p == eu {
		c.m.mediaWrites <- b
	} else {
		c.m.writes <- b
	}
	return nil
}
func (m *mock) send(p dbus.ObjectPath, b []byte) {
	m.bus.Emit(p, props+".PropertiesChanged", chars, map[string]dbus.Variant{"Value": v(b)}, []string{})
}
func payload(uid uint32, a ...string) []byte {
	b := make([]byte, 5)
	binary.LittleEndian.PutUint32(b[1:], uid)
	for i, s := range a {
		b = append(b, byte(i), byte(len(s)), byte(len(s)>>8))
		b = append(b, s...)
	}
	return b
}

// A private loopback bus can be used by a sandbox without Unix listen sockets.
// Anonymous auth is confined to this test executable; production uses the system bus.
func TestMain(m *testing.M) {
	if os.Getenv("ANCS_PRIVATE_FIXTURE") == "child" {
		runHelper(func() (*dbus.Conn, error) { return dbus.ConnectSystemBus(dbus.WithAuth(dbus.AuthAnonymous())) })
		os.Exit(0)
	}
	os.Exit(m.Run())
}
func TestANCSOnPrivateBus(t *testing.T) {
	bin := os.Getenv("ANCS_BIN")
	if bin == "" {
		t.Skip("set ANCS_BIN and run using dbus-run-session")
	}
	var opts []dbus.ConnOption
	if os.Getenv("ANCS_PRIVATE_FIXTURE") == "parent" {
		opts = append(opts, dbus.WithAuth(dbus.AuthAnonymous()))
	}
	bus, e := dbus.ConnectSessionBus(opts...)
	if e != nil {
		t.Fatal(e)
	}
	defer bus.Close()
	if _, e = bus.RequestName(bluez, dbus.NameFlagDoNotQueue); e != nil {
		t.Fatal(e)
	}
	m := &mock{bus: bus, mediaWrites: make(chan []byte, 20), connected: false, watch: make(map[dbus.ObjectPath]bool), writes: make(chan []byte, 8)}
	for path, iface := range map[dbus.ObjectPath]string{"/": objects, "/org/bluez": agents, ad: manager, phone: devIface} {
		if e := bus.Export(m, path, iface); e != nil {
			t.Fatal(e)
		}
	}
	for _, path := range []dbus.ObjectPath{dp, np, cp, rc, eu} {
		if e := bus.Export(characteristic{m, path}, path, chars); e != nil {
			t.Fatal(e)
		}
	}
	dir := t.TempDir()
	args := []string{dir, "pair"}
	if emu := os.Getenv("ANCS_EMULATOR"); emu != "" {
		args = append([]string{bin}, args...)
		bin = emu
	}
	cmd := exec.Command(bin, args...)
	cmd.Env = append(os.Environ(), "DBUS_SYSTEM_BUS_ADDRESS="+os.Getenv("DBUS_SESSION_BUS_ADDRESS"))
	if os.Getenv("ANCS_PRIVATE_FIXTURE") == "parent" {
		cmd.Env = append(cmd.Env, "ANCS_PRIVATE_FIXTURE=child")
	}
	in, _ := cmd.StdinPipe()
	out, _ := cmd.StdoutPipe()
	var log bytes.Buffer
	cmd.Stderr = &log
	if e := cmd.Start(); e != nil {
		t.Fatal(e)
	}
	defer func() { in.Close(); cmd.Process.Kill(); cmd.Wait(); t.Log(log.String()) }()
	feed := make(chan msg, 100)
	go func() {
		defer close(feed)
		s := bufio.NewScanner(out)
		for s.Scan() {
			var j msg
			if json.Unmarshal(s.Bytes(), &j) == nil {
				feed <- j
			}
		}
	}()
	wait := func(kind string, f func(msg) bool) msg {
		t.Helper()
		timeout := time.After(12 * time.Second)
		for {
			select {
			case j, ok := <-feed:
				if !ok {
					t.Fatal("helper closed", kind)
				}
				if j["t"] == kind && (f == nil || f(j)) {
					return j
				}
			case <-timeout:
				t.Fatal("timeout", kind)
			}
		}
	}
	prompt := wait("prompt", nil)
	if prompt["code"] != "012938" {
		t.Fatal(prompt)
	}
	fmt.Fprintf(in, "%d 1\n", int(prompt["token"].(float64)))
	ready := func(j msg) bool { return j["on"] == true }
	wait("state", ready)
	m.mu.Lock()
	adFields := m.adProps
	regs := append([]dbus.ObjectPath{}, m.regs...)
	m.mu.Unlock()
	if adFields["Appearance"].Value() != uint16(0xc2) || !reflect.DeepEqual(adFields["SolicitUUIDs"].Value(), []string{ancsUUID}) || !reflect.DeepEqual(regs, []dbus.ObjectPath{dp, np}) {
		t.Fatal(adFields, regs)
	}
	if _, e := os.Stat(filepath.Join(dir, "iphone-bond")); e != nil {
		t.Fatal(e)
	}
	if bat := wait("battery", nil); bat["v"] != float64(64) {
		t.Fatal(bat)
	}
	// Exercise actionable notifications. Bit 3 is a positive action, not the historical flag.
	read := func(uid uint32, a ...string) {
		t.Helper()
		select {
		case req := <-m.writes:
			if !bytes.Equal(req, attributesRequest(uid)) {
				t.Fatalf("wrong request: %x", req)
			}
		case <-time.After(3 * time.Second):
			t.Fatal("no Control Point request")
		}
		b := payload(uid, a...)
		for i := 0; i < len(b); i += 7 {
			end := i + 7
			if end > len(b) {
				end = len(b)
			}
			m.send(dp, b[i:end])
		}
	}
	m.send(np, []byte{0, 8, 4, 1, 42, 0, 0, 0})
	read(42, "com.apple.MobileSMS", "Thông", "", "Chào từ iPhone 📱")
	d := wait("detail", nil)
	if d["body"] != "Chào từ iPhone 📱" || d["app"] != "Tin nhắn" {
		t.Fatal(d)
	}
	m.send(np, []byte{1, 8, 4, 1, 42, 0, 0, 0})
	read(42, "com.apple.MobileSMS", "Thông", "", "Nội dung mới")
	d2 := wait("detail", nil)
	if d2["id"] != d["id"] || d2["body"] != "Nội dung mới" {
		t.Fatal(d2)
	}
	m.send(np, []byte{0, 24, 1, 1, 51, 0, 0, 0})
	ring := wait("ring", nil)
	read(51, "com.apple.mobilephone", "Người gọi", "", "")
	detail := wait("detail", nil)
	if detail["id"] != ring["id"] {
		t.Fatal(detail)
	}
	// 2.1: decline from the Brick = ANCS Perform Notification Action, negative.
	if detail["flags"] != float64(24) {
		t.Fatal("call flags", detail)
	}
	fmt.Fprintf(in, "action %s 1\n", ring["id"])
	select {
	case req := <-m.writes:
		if !bytes.Equal(req, performRequest(51, 1)) {
			t.Fatalf("wrong action request: %x", req)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no Perform Notification Action")
	}
	if res := wait("action_result", nil); res["ok"] != true || res["id"] != ring["id"] {
		t.Fatal(res)
	}
	m.send(np, []byte{2, 24, 1, 0, 51, 0, 0, 0})
	if rem := wait("removed", nil); rem["id"] != ring["id"] {
		t.Fatal(rem)
	}
	m.send(np, []byte{0, 4, 4, 1, 60, 0, 0, 0})
	wait("state", func(j msg) bool { return j["raw"] == float64(5) })
	select {
	case <-m.writes:
		t.Fatal("replayed historical notification")
	case <-time.After(100 * time.Millisecond):
	}
	m.mu.Lock()
	m.connected = false
	m.watch = make(map[dbus.ObjectPath]bool)
	m.mu.Unlock()
	bus.Emit(phone, props+".PropertiesChanged", devIface, map[string]dbus.Variant{"Connected": v(false)}, []string{})
	wait("disconnect", nil)
	m.mu.Lock()
	m.connected = true
	m.mu.Unlock()
	wait("state", ready)
	m.send(np, []byte{0, 0, 4, 1, 42, 0, 0, 0})
	read(42, "com.facebook.Messenger", "An", "", "Xin chào")
	newmsg := wait("detail", nil)
	if newmsg["app"] != "Messenger" || newmsg["id"] == d["id"] {
		t.Fatal(newmsg)
	}
	// GATT rediscovery alone must preserve the real link, UID namespace and subscriptions.
	m.mu.Lock()
	before := len(m.regs)
	m.resolving = true
	m.mu.Unlock()
	bus.Emit(phone, props+".PropertiesChanged", devIface, map[string]dbus.Variant{"ServicesResolved": v(false)}, []string{})
	time.Sleep(1100 * time.Millisecond)
	m.mu.Lock()
	m.resolving = false
	m.missingNotify = true
	m.media = true
	m.mu.Unlock()
	bus.Emit(phone, props+".PropertiesChanged", devIface, map[string]dbus.Variant{"ServicesResolved": v(true)}, []string{})
	readyMedia := wait("music_ready", nil)
	for _, expected := range [][]byte{{0, 1, 2}, {2, 0, 1, 2, 3}} {
		select {
		case got := <-m.mediaWrites:
			if !bytes.Equal(got, expected) {
				t.Fatal("AMS subscriptions", got)
			}
		case <-time.After(4 * time.Second):
			t.Fatal("no AMS subscriptions")
		}
	}
	m.mu.Lock()
	after := append([]dbus.ObjectPath(nil), m.regs[before:]...)
	m.mu.Unlock()
	if !reflect.DeepEqual(after, []dbus.ObjectPath{rc, eu}) {
		t.Fatal("unexpected resubscription", after)
	}
	m.send(rc, []byte{2, 3, 4, 5, 6})
	m.send(eu, append([]byte{2, 2, 0}, []byte("Nhạc iPhone")...))
	title := wait("music", nil)
	if title["title"] != "Nhạc iPhone" {
		t.Fatal(title)
	}
	fmt.Fprintf(in, "media %s 3\n", readyMedia["session"])
	select {
	case cmd := <-m.mediaWrites:
		if !bytes.Equal(cmd, []byte{3}) {
			t.Fatal("wrong command", cmd)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no AMS command")
	}
	// Unknown bundle, fragmented display name supplied by iOS.
	m.send(np, []byte{0, 0, 4, 1, 88, 0, 0, 0})
	read(88, "org.example.fixture", "Tú", "", "Nội dung")
	id := "org.example.fixture"
	request := append(append([]byte{1}, []byte(id)...), 0, 0)
	select {
	case got := <-m.writes:
		if !bytes.Equal(got, request) {
			t.Fatal(got)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no app lookup")
	}
	response := append(request, 4, 0, 'D', 'e', 'm', 'o')
	m.send(dp, response[:7])
	m.send(dp, response[7:])
	if d := wait("detail", nil); d["app"] != "Demo" || d["from"] != "Tú" {
		t.Fatal(d)
	}
	// Simulate the suspend script stopping BlueZ and starting it again.
	if _, e := bus.ReleaseName(bluez); e != nil {
		t.Fatal(e)
	}
	wait("disconnect", nil)
	m.mu.Lock()
	m.watch = make(map[dbus.ObjectPath]bool)
	m.missingNotify = false
	m.connected = false
	m.mu.Unlock()
	if _, e := bus.RequestName(bluez, dbus.NameFlagDoNotQueue); e != nil {
		t.Fatal(e)
	}
	wait("state", ready)
	again := wait("music_ready", nil)
	if again["session"] == readyMedia["session"] {
		t.Fatal("stale music session")
	}
	m.send(np, []byte{0, 0, 4, 1, 90, 0, 0, 0})
	read(90, "vn.vncom.zing.zalo", "Tú", "", "Sau khi đánh thức")
	if d := wait("detail", nil); d["app"] != "Zalo" || d["from"] != "Tú" {
		t.Fatal(d)
	}
	m.mu.Lock()
	count := m.adCount
	m.mu.Unlock()
	if count < 2 {
		t.Fatal("advertising not restored")
	}

}
func TestFragmentsAndBounds(t *testing.T) {
	b := payload(1, "app", "Minh", "", "Tin nhắn")
	for i := 0; i < len(b); i++ {
		_, ok, e := attributes(1, b[:i])
		if e != nil || ok {
			t.Fatalf("prefix %d", i)
		}
	}
	if _, ok, e := attributes(1, b); e != nil || !ok {
		t.Fatal(e)
	}
	if _, _, e := attributes(2, b); e == nil {
		t.Fatal("foreign UID accepted")
	}
	if _, _, e := attributes(1, payload(1, strings.Repeat("x", 5000), "", "", "")); e == nil {
		t.Fatal("unbounded payload")
	}
}

func TestNotificationIdentity(t *testing.T) {
	for _, bundle := range []string{"vn.com.vng.zingalo", "vn.vncom.zing.zalo"} {
		if appName(bundle) != "Zalo" {
			t.Fatal(bundle)
		}
	}
	app, from, _ := displayNotification(1, [4]string{"com.apple.mobilephone", "Tú", "Zalo Audio", ""})
	if app != "Zalo" || from != "Tú" {
		t.Fatal(app, from)
	}
	app, from, _ = displayNotification(1, [4]string{"com.apple.mobilephone", "Điện thoại", "Tú", ""})
	if app != "Điện thoại" || from != "Tú" {
		t.Fatal(app, from)
	}
	if appName("org.unknown.test") != "Ứng dụng" {
		t.Fatal("raw ID visible")
	}
}

func (m *mock) RemoveDevice(p dbus.ObjectPath) *dbus.Error {
	m.mu.Lock()
	m.removed = append(m.removed, p)
	m.paired, m.connected = false, false
	m.mu.Unlock()
	return nil
}

// startResume runs the helper against a bonded, connected iPhone.
func startResume(t *testing.T, extraEnv ...string) (*mock, string, func(string, time.Duration) msg, func(string)) {
	t.Helper()
	bin := os.Getenv("ANCS_BIN")
	if bin == "" {
		t.Skip("set ANCS_BIN and run using dbus-run-session")
	}
	bus, e := dbus.ConnectSessionBus()
	if e != nil {
		t.Fatal(e)
	}
	t.Cleanup(func() { bus.Close() })
	if _, e = bus.RequestName(bluez, dbus.NameFlagDoNotQueue); e != nil {
		t.Fatal(e)
	}
	m := &mock{bus: bus, mediaWrites: make(chan []byte, 20), connected: true, paired: true, media: true, watch: make(map[dbus.ObjectPath]bool), writes: make(chan []byte, 8)}
	for path, iface := range map[dbus.ObjectPath]string{"/": objects, "/org/bluez": agents, ad: manager, phone: devIface} {
		if e := bus.Export(m, path, iface); e != nil {
			t.Fatal(e)
		}
	}
	bus.Export(m, ad, bluez+".Adapter1")
	for _, path := range []dbus.ObjectPath{dp, np, cp, rc, eu} {
		bus.Export(characteristic{m, path}, path, chars)
	}
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, "iphone-bond"), []byte("AA:00:00:00:00:01"), 0600)
	cmd := exec.Command(bin, dir, "resume")
	cmd.Env = append(append(os.Environ(), "DBUS_SYSTEM_BUS_ADDRESS="+os.Getenv("DBUS_SESSION_BUS_ADDRESS")), extraEnv...)
	in, _ := cmd.StdinPipe()
	out, _ := cmd.StdoutPipe()
	var logs bytes.Buffer
	cmd.Stderr = &logs
	if e := cmd.Start(); e != nil {
		t.Fatal(e)
	}
	t.Cleanup(func() { in.Close(); cmd.Process.Kill(); cmd.Wait(); t.Log(logs.String()) })
	feed := make(chan msg, 100)
	go func() {
		defer close(feed)
		s := bufio.NewScanner(out)
		for s.Scan() {
			var j msg
			if json.Unmarshal(s.Bytes(), &j) == nil {
				feed <- j
			}
		}
	}()
	wait := func(kind string, d time.Duration) msg {
		t.Helper()
		timeout := time.After(d)
		for {
			select {
			case j, ok := <-feed:
				if !ok {
					t.Fatal("helper closed waiting for", kind)
				}
				if j["t"] == kind {
					return j
				}
			case <-timeout:
				t.Fatal("timeout", kind)
			}
		}
	}
	send := func(line string) { fmt.Fprintln(in, line) }
	return m, dir, wait, send
}

// Over Classic iOS answers only the subscription and then stays silent: the
// helper must not subscribe or send AMS/Control Point requests at all.
func TestClassicLinkIsNotUsed(t *testing.T) {
	m, _, wait, _ := startResume(t, "NXT_ANCS_TEST_LINK=classic")
	if c := wait("classic", 12*time.Second); !strings.Contains(c["text"].(string), "ghép lại") {
		t.Fatal(c)
	}
	time.Sleep(2500 * time.Millisecond)
	m.mu.Lock()
	regs := len(m.regs)
	m.mu.Unlock()
	if regs != 0 {
		t.Fatalf("subscribed over Classic: %d registrations", regs)
	}
	select {
	case w := <-m.mediaWrites:
		t.Fatalf("AMS write over Classic: %x", w)
	default:
	}
}

// Forget removes the stored iPhone from BlueZ and the bond file, then exits.
func TestForgetRemovesBond(t *testing.T) {
	m, dir, wait, send := startResume(t, "NXT_ANCS_TEST_LINK=le")
	wait("music_ready", 12*time.Second)
	send("forget")
	wait("forgotten", 8*time.Second)
	m.mu.Lock()
	removed := append([]dbus.ObjectPath(nil), m.removed...)
	m.mu.Unlock()
	if len(removed) != 1 || removed[0] != phone {
		t.Fatal("RemoveDevice", removed)
	}
	if _, e := os.Stat(filepath.Join(dir, "iphone-bond")); !os.IsNotExist(e) {
		t.Fatal("bond file kept")
	}
}

// After a reconnect BlueZ may still hold our notify session: "Already
// notifying" means subscribed, not a failure to retry forever.
func TestAlreadyNotifyingIsSubscribed(t *testing.T) {
	if !alreadyNotifying(dbus.MakeFailedError(fmt.Errorf("Already notifying"))) || alreadyNotifying(nil) || !okNotify(nil) {
		t.Fatal("Already notifying must count as subscribed")
	}
}
