//go:build !windows

package spawn

import "os/exec"

// hideConsole does nothing here: only Windows gives a child program a console.
func hideConsole(*exec.Cmd) {}
