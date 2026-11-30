// Package spawn starts a Claude session from a brief in a new background tmux window:
// what /new-window and a follow-up's session both do (tmux-strip spawn, claude-pane open,
// AGT-65). The window runs at-claude, which every Claude window is (HOMECFG-246), with the
// brief as its first prompt, read from a file saved under ~/.claude-spawn and never typed.
// Below Medium integrity, as a Low claude's tools run, tmux refuses a new window, so the
// session's at-claude host opens it instead (at-claude open-window).
package spawn

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"time"

	"forgejo.romaine.life/romaine-life/strip-protocol"
)

// Tmux runs one tmux command against the server the window opens in and returns its
// output; a test replaces it.
type Tmux func(args ...string) (string, error)

// Window is one session to start.
type Window struct {
	// Target is the tmux session the window opens in, by name or id.
	Target string
	// Dir is the folder the session starts in.
	Dir string
	// Name is the session's name from its first moment (ATC-190); "" lets at-claude
	// name it.
	Name string
	// Brief is the saved prompt file, from SaveBrief.
	Brief string
	// SpawnedBy is the session that started it, kept as its origin (HOMECFG-181).
	SpawnedBy string
	// Env is more NAME=value settings for the window: a follow-up's (FollowUpEnv), or,
	// opened for another PC's session, its spawner's name and mode.
	Env []string
}

// FollowUpEnv are a follow-up's settings for its session's window (tmux-strip spawn), the
// only ones a window opened for a session below Medium takes.
var FollowUpEnv = []string{"AT_TMUX_FOLLOWUP", "AT_TMUX_FOLLOWUP_FROM"}

// SaveBrief writes the prompt to ~/.claude-spawn/<stem>-<stamp>.md, where a spawned
// session's starting prompt is kept (claude-transcripts recognises a launch by it), and
// returns the file.
func SaveBrief(home, stem, prompt string, now time.Time) (string, error) {
	dir := filepath.Join(home, ".claude-spawn")
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return "", err
	}
	file := filepath.Join(dir, stem+"-"+now.Format("20060102-150405")+".md")
	return file, os.WriteFile(file, []byte(prompt+"\n"), 0o600)
}

// Open opens the window, in the background, and returns its id. Below Medium integrity
// it asks the session's host to (throughHost), and tmux isn't called.
func Open(tmux Tmux, w Window) (string, error) {
	if Below() {
		return throughHost(w)
	}
	app, err := tmux("show-options", "-gqv", "@claude-app")
	if err != nil {
		return "", err
	}
	if app = strings.TrimSpace(app); app != "at-claude" {
		return "", fmt.Errorf("tmux's @claude-app is %q: a spawned session runs in at-claude", app)
	}
	args := []string{"new-window", "-d", "-P", "-F", "#{window_id}", "-t", w.Target + ":", "-c", w.Dir}
	if w.SpawnedBy != "" {
		args = append(args, "-e", "AT_TMUX_SPAWNED_BY="+w.SpawnedBy)
	}
	args = append(args, "-e", "AT_TMUX_SPAWN_BRIEF="+w.Brief)
	for _, e := range w.Env {
		args = append(args, "-e", e)
	}
	args = append(args, "at-claude.exe", "-prompt-file", w.Brief)
	if w.Name != "" {
		args = append(args, "-name", w.Name)
	}
	window, err := tmux(args...)
	return strings.TrimSpace(window), err
}

// Below says this process runs below Medium integrity, as a Low claude's tools do. A
// caller's test that stands in for tmux sets it to say no, so it stays on tmux's path at
// whatever level the test runs.
var Below = func() bool { return records.OwnLevel() < records.LevelMedium }

// askHost runs `at-claude open-window` with args and returns what it printed; a test
// replaces it.
var askHost = func(args ...string) (string, error) {
	cmd := exec.Command("at-claude", append([]string{"open-window"}, args...)...)
	hideConsole(cmd)
	var stderr bytes.Buffer
	cmd.Stderr = &stderr
	out, err := cmd.Output()
	if err != nil {
		return "", fmt.Errorf("at-claude open-window: %v %s", err, strings.TrimSpace(stderr.String()))
	}
	return strings.TrimSpace(string(out)), nil
}

// throughHost has the at-claude host of the session that spawns the window open it: the
// host checks the request and runs the installed claude-pane at its own level, which opens
// it through tmux as Open does there, in the host's own tmux session, which is the
// spawner's, so Target isn't sent. The spawner is the session the host is found by.
func throughHost(w Window) (string, error) {
	if w.SpawnedBy == "" {
		return "", errors.New("below Medium integrity the spawning session's at-claude opens the window, and no spawning session is named to find it by")
	}
	args := []string{"-session", w.SpawnedBy, "-C", w.Dir, "-prompt-file", w.Brief}
	if w.Name != "" {
		args = append(args, "-name", w.Name)
	}
	for _, e := range w.Env {
		args = append(args, "-env", e)
	}
	window, err := askHost(args...)
	if err != nil {
		return "", err
	}
	if !strings.HasPrefix(window, "@") {
		return "", fmt.Errorf("at-claude open-window printed %q, not a window", window)
	}
	return window, nil
}
