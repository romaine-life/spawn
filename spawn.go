// Package spawn starts a Claude session from a brief in a new background tab of the
// world: what /new-window and a follow-up's session both do (strip spawn,
// claude-pane open, AGT-65). The tab runs at-claude, which every Claude tab is
// (HOMECFG-246), with the brief as its first prompt, read from a file saved under
// ~/.claude-spawn and never typed. Below Medium integrity, as a Low claude's tools run,
// the world refuses a new tab, so the session's at-claude host opens it instead
// (at-claude open-window).
package spawn

import (
	"bytes"
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"time"

	lang "forgejo.romaine.life/ordos/language/gen/go"
	"forgejo.romaine.life/ordos/language/gen/go/self"
	"forgejo.romaine.life/ordos/strip-protocol"
)

// Tab is one session to start.
type Tab struct {
	// Session is the session the tab opens in.
	Session *lang.SessionId
	// Dir is the folder the session starts in.
	Dir string
	// Name is the session's name from its first moment (ATC-190); "" lets at-claude
	// name it.
	Name string
	// Brief is the saved prompt file, from SaveBrief.
	Brief string
	// SpawnedBy is the session that started it, kept as its origin (HOMECFG-181).
	SpawnedBy string
	// SpawnerName and SpawnerMode are the spawning session's name and permission mode,
	// for a tab opened for another PC's session.
	SpawnerName, SpawnerMode string
	// FollowUp and FollowUpFrom are a follow-up's work package and the session that filed
	// it (strip spawn): the only facts a tab opened for a session below Medium
	// takes.
	FollowUp, FollowUpFrom string
}

// The new tab's facts, set as its options by the TabNew that opens it, before its
// program starts, and read by the session in it from its own pane, which the world
// answers (language-and-tools 3: tools read no environment).
const (
	OptionSpawnBrief   = "@at-spawn-brief"
	OptionSpawnedBy    = "@at-spawned-by"
	OptionSpawnerName  = "@at-spawner-name"
	OptionSpawnerMode  = "@at-spawner-mode"
	OptionFollowUp     = "@at-followup"
	OptionFollowUpFrom = "@at-followup-from"
)

// Options is the tab's facts as the options its TabNew sets: each one given, and
// the brief always.
func (w Tab) Options() map[string]string {
	options := map[string]string{OptionSpawnBrief: w.Brief}
	for name, value := range map[string]string{OptionSpawnedBy: w.SpawnedBy, OptionSpawnerName: w.SpawnerName,
		OptionSpawnerMode: w.SpawnerMode, OptionFollowUp: w.FollowUp, OptionFollowUpFrom: w.FollowUpFrom} {
		if value != "" {
			options[name] = value
		}
	}
	return options
}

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

// The option naming the app every Claude tab runs.
const appOption = "@claude-app"

// Open opens the tab, in the background, and returns it. Below Medium integrity it
// asks the session's host to (throughHost), and the world isn't asked.
func Open(ctx context.Context, world *lang.World, w Tab) (*lang.TabId, error) {
	if Below() {
		return throughHost(w)
	}
	if w.Session == nil {
		return nil, errors.New("no session to open the tab in")
	}
	options, err := world.OptionShow(ctx, &lang.OptionShow{Global: true, Name: &[]string{appOption}[0], Quiet: true})
	if err != nil {
		return nil, err
	}
	app := options.Get(appOption).GetText()
	if app != "at-claude" {
		return nil, fmt.Errorf("the world's %s is %q: a spawned session runs in at-claude", appOption, app)
	}
	args := []string{"-prompt-file", w.Brief}
	if w.Name != "" {
		args = append(args, "-name", w.Name)
	}
	argv, err := role("at-claude", args...)
	if err != nil {
		return nil, err
	}
	made, err := world.TabNew(ctx, &lang.TabNew{
		Target:   lang.SessionTarget(w.Session.GetId()),
		Detached: true,
		Options:  w.Options(),
		Program:  &lang.Program{Argv: argv, WorkingDirectory: w.Dir},
	})
	if err != nil {
		return nil, err
	}
	return made.GetTab(), nil
}

// role is the argv that starts a role of the world: this build's ordos.exe with the role
// first, never a name looked up on PATH nor the hard link this process was started by
// (ordos.md 2.1, at-protocol self). A test replaces it.
var role = self.Role

// Below says this process runs below Medium integrity, as a Low claude's tools do. A
// caller's test that stands in for the world sets it to say no, so it stays on the
// world's path at whatever level the test runs.
var Below = func() bool { return records.OwnLevel() < records.LevelMedium }

// askHost runs `at-claude open-window` with args and returns what it printed; a test
// replaces it.
var askHost = func(args ...string) (string, error) {
	argv, err := role("at-claude", append([]string{"open-window"}, args...)...)
	if err != nil {
		return "", err
	}
	cmd := exec.Command(argv[0], argv[1:]...)
	hideConsole(cmd)
	var stderr bytes.Buffer
	cmd.Stderr = &stderr
	out, err := cmd.Output()
	if err != nil {
		return "", fmt.Errorf("at-claude open-window: %v %s", err, strings.TrimSpace(stderr.String()))
	}
	return strings.TrimSpace(string(out)), nil
}

// throughHost has the at-claude host of the session that spawns the tab open it: the
// host checks the request and runs claude-pane at its own level, which opens it through
// the world as Open does there, in the host's own session, which is the spawner's, so
// Session isn't sent. The spawner is the session the host is found by, and a follow-up's
// facts are the only ones it passes on.
func throughHost(w Tab) (*lang.TabId, error) {
	if w.SpawnedBy == "" {
		return nil, errors.New("below Medium integrity the spawning session's at-claude opens the tab, and no spawning session is named to find it by")
	}
	if w.SpawnerName != "" || w.SpawnerMode != "" {
		return nil, errors.New("below Medium integrity a new tab takes only a follow-up's facts, not a spawner's name or mode")
	}
	args := []string{"-session", w.SpawnedBy, "-C", w.Dir, "-prompt-file", w.Brief}
	if w.Name != "" {
		args = append(args, "-name", w.Name)
	}
	if w.FollowUp != "" {
		args = append(args, "-followup", w.FollowUp)
	}
	if w.FollowUpFrom != "" {
		args = append(args, "-followup-from", w.FollowUpFrom)
	}
	tab, err := askHost(args...)
	if err != nil {
		return nil, err
	}
	id, err := strconv.ParseUint(strings.TrimPrefix(tab, "@"), 10, 32)
	if !strings.HasPrefix(tab, "@") || err != nil {
		return nil, fmt.Errorf("at-claude open-window printed %q, not a tab", tab)
	}
	return &lang.TabId{Id: uint32(id)}, nil
}
