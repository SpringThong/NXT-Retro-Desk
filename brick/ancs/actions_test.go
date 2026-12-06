// SPDX-License-Identifier: GPL-3.0-only
package main

import (
	"bytes"
	"testing"
)

func TestPerformRequest(t *testing.T) {
	if got := performRequest(0x01020304, 1); !bytes.Equal(got, []byte{2, 4, 3, 2, 1, 1}) {
		t.Fatalf("%x", got)
	}
}
