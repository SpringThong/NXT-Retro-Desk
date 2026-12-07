// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"image"
	_ "image/jpeg"
	"image/png"
	"io"
	"log"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"time"
)

type iconJob struct{ bundle, name string }

func validBundle(s string) bool {
	if len(s) < 3 || len(s) > 255 || !strings.Contains(s, ".") {
		return false
	}
	for _, r := range s {
		if !(r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' || r == '.' || r == '-') {
			return false
		}
	}
	return true
}
func appleURL(u *url.URL) bool {
	h := strings.ToLower(u.Hostname())
	return u.Scheme == "https" && (h == "itunes.apple.com" || strings.HasSuffix(h, ".mzstatic.com"))
}
func fetchSmall(ctx context.Context, client *http.Client, u string, limit int64) ([]byte, error) {
	req, e := http.NewRequestWithContext(ctx, "GET", u, nil)
	if e != nil || !appleURL(req.URL) {
		return nil, errors.New("bad artwork URL")
	}
	res, e := client.Do(req)
	if e != nil {
		return nil, e
	}
	defer res.Body.Close()
	if res.StatusCode != 200 {
		return nil, errors.New("asset unavailable")
	}
	b, e := io.ReadAll(io.LimitReader(res.Body, limit+1))
	if int64(len(b)) > limit {
		return nil, errors.New("asset too large")
	}
	return b, e
}

// 2.1: apps missing from the Vietnamese App Store (regional apps, LINE/Kakao
// variants) are looked up in the US store before giving up.
func iconPNG(ctx context.Context, client *http.Client, bundle string) (b []byte, e error) {
	for _, country := range []string{"vn", "us"} {
		if b, e = iconPNGIn(ctx, client, bundle, country); e == nil {
			return b, nil
		}
	}
	return nil, e
}
func iconPNGIn(ctx context.Context, client *http.Client, bundle, country string) ([]byte, error) {
	b, e := fetchSmall(ctx, client, "https://itunes.apple.com/lookup?country="+country+"&bundleId="+url.QueryEscape(bundle), 512<<10)
	if e != nil {
		return nil, e
	}
	var result struct {
		Results []struct{ BundleID, ArtworkURL100 string }
	}
	if e = json.Unmarshal(b, &result); e != nil {
		return nil, e
	}
	for _, r := range result.Results {
		if !strings.EqualFold(r.BundleID, bundle) {
			continue
		}
		b, e = fetchSmall(ctx, client, r.ArtworkURL100, 256<<10)
		if e != nil {
			return nil, e
		}
		config, _, e := image.DecodeConfig(bytes.NewReader(b))
		if e != nil || config.Width < 1 || config.Height < 1 || config.Width > 256 || config.Height > 256 {
			break
		}
		im, _, e := image.Decode(bytes.NewReader(b))
		if e != nil {
			return nil, e
		}
		var out bytes.Buffer
		e = png.Encode(&out, im)
		return out.Bytes(), e
	}
	return nil, errors.New("artwork unavailable")
}
func iconWorker(ctx context.Context, data string, jobs <-chan iconJob) {
	dir := filepath.Join(data, "media_assets")
	if os.MkdirAll(dir, 0700) != nil {
		return
	}
	indexPath := filepath.Join(dir, "ios-icons.json")
	index := map[string]string{}
	if b, e := os.ReadFile(indexPath); e == nil && len(b) < 65536 {
		_ = json.Unmarshal(b, &index)
	}
	if index == nil {
		index = map[string]string{}
	}
	recent := map[string]time.Time{}
	client := &http.Client{Timeout: 5 * time.Second, CheckRedirect: func(r *http.Request, via []*http.Request) error {
		if len(via) > 2 || !appleURL(r.URL) {
			return errors.New("bad redirect")
		}
		return nil
	}}
	for {
		select {
		case <-ctx.Done():
			return
		case j := <-jobs:
			if !validBundle(j.bundle) || j.name == "Ứng dụng" {
				continue
			}
			id := index[j.bundle]
			if digest, e := hex.DecodeString(id); e != nil || len(digest) != 32 {
				id = ""
			} else if _, e = os.Stat(filepath.Join(dir, "1_"+id+".img")); e != nil {
				id = ""
			}
			if id == "" {
				if len(index) >= 128 || time.Since(recent[j.bundle]) < 15*time.Minute {
					continue
				}
				if len(recent) >= 256 {
					recent = map[string]time.Time{}
				}
				recent[j.bundle] = time.Now()
				b, e := iconPNG(ctx, client, j.bundle)
				if e != nil {
					continue
				}
				id = fmt.Sprintf("%x", sha256.Sum256(b))
				f := filepath.Join(dir, "1_"+id+".img")
				if os.WriteFile(f+".tmp", b, 0600) != nil || os.Rename(f+".tmp", f) != nil {
					continue
				}
				index[j.bundle] = id
				raw, _ := json.Marshal(index)
				if os.WriteFile(indexPath+".tmp", raw, 0600) == nil {
					os.Rename(indexPath+".tmp", indexPath)
				}
			}
			emit(msg{"t": "app_icon", "app": j.name, "hash": id})
		}
	}
}
func (r *reader) publishDetail(m msg) {
	bundle, _ := m["bundle"].(string)
	delete(m, "bundle")
	emit(m)
	if r.icons != nil && validBundle(bundle) {
		name, _ := m["app"].(string)
		select {
		case r.icons <- iconJob{bundle, name}:
		default:
		}
	}
}

// ---------- iPhone cover art ----------
// AMS carries title, artist and album but no artwork. Look the track up in the
// public iTunes Search API (needs Wi-Fi) and keep the picture next to the
// other media assets, keyed like any other asset: 1_<sha256>.img.

type coverJob struct{ artist, title, album string }

type coverEntry struct {
	Key string `json:"k"`
	ID  string `json:"id"`
	At  int64  `json:"at"`
}

func normalize(s string) string {
	s = strings.ToLower(strings.TrimSpace(s))
	s = strings.TrimSuffix(s, "…")
	for _, cut := range []string{" (feat", " (ft", " - remaster", " (remaster", " (official"} {
		if i := strings.Index(s, cut); i > 0 {
			s = s[:i]
		}
	}
	return strings.TrimSpace(s)
}

func coverURL(ctx context.Context, client *http.Client, job coverJob) (string, error) {
	term := strings.TrimSpace(strings.TrimSuffix(job.artist, "…") + " " + strings.TrimSuffix(job.title, "…"))
	b, e := fetchSmall(ctx, client, "https://itunes.apple.com/search?media=music&entity=song&limit=8&country=vn&term="+url.QueryEscape(term), 512<<10)
	if e != nil {
		return "", e
	}
	var result struct {
		Results []struct{ TrackName, ArtistName, CollectionName, ArtworkURL100 string }
	}
	if e = json.Unmarshal(b, &result); e != nil {
		return "", e
	}
	best, score := "", -1
	for _, r := range result.Results {
		if r.ArtworkURL100 == "" {
			continue
		}
		s := 0
		if normalize(r.TrackName) == normalize(job.title) {
			s += 4
		} else if strings.Contains(normalize(r.TrackName), normalize(job.title)) {
			s += 2
		}
		if job.artist != "" && strings.Contains(normalize(r.ArtistName), normalize(strings.Split(job.artist, ",")[0])) {
			s += 3
		}
		if job.album != "" && normalize(r.CollectionName) == normalize(job.album) {
			s++
		}
		if s > score {
			best, score = r.ArtworkURL100, s
		}
	}
	if best == "" || score < 2 {
		return "", errors.New("no matching artwork")
	}
	return strings.Replace(best, "100x100bb", "400x400bb", 1), nil
}

func coverWorker(ctx context.Context, data string, jobs <-chan coverJob) {
	dir := filepath.Join(data, "media_assets")
	if os.MkdirAll(dir, 0700) != nil {
		return
	}
	indexPath := filepath.Join(dir, "ios-covers.json")
	var index []coverEntry
	if b, e := os.ReadFile(indexPath); e == nil && len(b) < 65536 {
		_ = json.Unmarshal(b, &index)
	}
	missed := map[string]time.Time{}
	client := &http.Client{Timeout: 6 * time.Second, CheckRedirect: func(r *http.Request, via []*http.Request) error {
		if len(via) > 2 || !appleURL(r.URL) {
			return errors.New("bad redirect")
		}
		return nil
	}}
	save := func() {
		raw, _ := json.Marshal(index)
		if os.WriteFile(indexPath+".tmp", raw, 0600) == nil {
			os.Rename(indexPath+".tmp", indexPath)
		}
	}
	for {
		select {
		case <-ctx.Done():
			return
		case j := <-jobs:
			key := normalize(j.artist) + "\x1f" + normalize(j.title)
			id := ""
			for i := range index {
				if index[i].Key == key {
					if _, e := os.Stat(filepath.Join(dir, "1_"+index[i].ID+".img")); e == nil {
						id = index[i].ID
						index[i].At = time.Now().Unix()
					}
				}
			}
			if id == "" {
				if time.Since(missed[key]) < 30*time.Minute {
					continue
				}
				if len(missed) > 256 {
					missed = map[string]time.Time{}
				}
				u, e := coverURL(ctx, client, j)
				var b []byte
				if e == nil {
					b, e = fetchSmall(ctx, client, u, 768<<10)
				}
				if e == nil {
					var c image.Config
					if c, _, e = image.DecodeConfig(bytes.NewReader(b)); e == nil && (c.Width < 16 || c.Height < 16 || c.Width > 1024 || c.Height > 1024) {
						e = errors.New("artwork size")
					}
				}
				if e != nil {
					log.Printf("COVER %q · %q: %v", j.artist, j.title, e)
					missed[key] = time.Now()
					continue
				}
				id = fmt.Sprintf("%x", sha256.Sum256(b))
				f := filepath.Join(dir, "1_"+id+".img")
				if os.WriteFile(f+".tmp", b, 0600) != nil || os.Rename(f+".tmp", f) != nil {
					continue
				}
				index = append(index, coverEntry{key, id, time.Now().Unix()})
				for len(index) > 64 { // drop the least recently used picture
					old := 0
					for i := range index {
						if index[i].At < index[old].At {
							old = i
						}
					}
					shared := false
					for i := range index {
						if i != old && index[i].ID == index[old].ID {
							shared = true
						}
					}
					if !shared {
						os.Remove(filepath.Join(dir, "1_"+index[old].ID+".img"))
					}
					index = append(index[:old], index[old+1:]...)
				}
				log.Printf("COVER %q · %q stored %s", j.artist, j.title, id[:12])
			}
			save()
			emit(msg{"t": "music_art", "hash": id})
		}
	}
}
