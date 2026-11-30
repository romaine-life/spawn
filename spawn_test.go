package spawn

import (
	"errors"
	"slices"
	"testing"
)

// level makes Open run as though below Medium integrity, or not, and records what it
// asks the host, answering window.
func level(t *testing.T, low bool, window string) *[][]string {
	t.Helper()
	oldBelow, oldAsk := Below, askHost
	t.Cleanup(func() { Below, askHost = oldBelow, oldAsk })
	asked := &[][]string{}
	Below = func() bool { return low }
	askHost = func(args ...string) (string, error) {
		*asked = append(*asked, args)
		return window, nil
	}
	return asked
}

func noTmux(t *testing.T) Tmux {
	return func(args ...string) (string, error) {
		t.Errorf("tmux ran below Medium: %q", args)
		return "", errors.New("tmux refuses a Low client")
	}
}

var window = Window{Target: "$3", Dir: `D:\repos\at-claude`, Name: "fix-tabs", Brief: `C:\Users\n\.claude-spawn\fix-tabs-1.md`,
	SpawnedBy: "abc-1", Env: []string{"AT_TMUX_FOLLOWUP=812", "AT_TMUX_FOLLOWUP_FROM=claude-abc-1"}}

// Below Medium, Open asks the spawning session's host to open the window, through
// at-claude open-window, with the folder, brief, name and follow-up settings, and never
// runs tmux.
func TestOpenBelowMediumAsksTheHost(t *testing.T) {
	asked := level(t, true, "@12")
	id, err := Open(noTmux(t), window)
	if err != nil || id != "@12" {
		t.Fatal(id, err)
	}
	want := []string{"-session", "abc-1", "-C", `D:\repos\at-claude`, "-prompt-file", `C:\Users\n\.claude-spawn\fix-tabs-1.md`,
		"-name", "fix-tabs", "-env", "AT_TMUX_FOLLOWUP=812", "-env", "AT_TMUX_FOLLOWUP_FROM=claude-abc-1"}
	if len(*asked) != 1 || !slices.Equal((*asked)[0], want) {
		t.Fatalf("asked the host %q, want %q", *asked, want)
	}
	unnamed := window
	unnamed.Name, unnamed.Env = "", nil
	if _, err := Open(noTmux(t), unnamed); err != nil || slices.Contains((*asked)[1], "-name") {
		t.Fatalf("an unnamed window: %q %v", (*asked)[1], err)
	}
}

// Below Medium with no spawning session there is no host to ask; a host's answer that
// isn't a window is an error.
func TestOpenBelowMediumRefusals(t *testing.T) {
	asked := level(t, true, "@12")
	orphan := window
	orphan.SpawnedBy = ""
	if _, err := Open(noTmux(t), orphan); err == nil || len(*asked) != 0 {
		t.Fatalf("opened with no spawning session: %v %q", err, *asked)
	}
	level(t, true, "no window here")
	if _, err := Open(noTmux(t), window); err == nil {
		t.Fatal("took an answer that names no window")
	}
}

// At Medium, Open runs tmux new-window as ever and asks no host.
func TestOpenAtMediumRunsTmux(t *testing.T) {
	asked := level(t, false, "@12")
	var ran [][]string
	tmux := func(args ...string) (string, error) {
		ran = append(ran, args)
		if args[0] == "show-options" {
			return "at-claude", nil
		}
		return "@7\n", nil
	}
	id, err := Open(tmux, window)
	if err != nil || id != "@7" || len(*asked) != 0 {
		t.Fatal(id, err, *asked)
	}
	if last := ran[len(ran)-1]; last[0] != "new-window" || !slices.Contains(last, "$3:") || !slices.Contains(last, "AT_TMUX_FOLLOWUP=812") {
		t.Fatalf("tmux ran %q", last)
	}
}
