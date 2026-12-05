package spawn

import (
	"context"
	"errors"
	"maps"
	"slices"
	"testing"

	lang "forgejo.romaine.life/ordos/language/gen/go"
	"forgejo.romaine.life/ordos/language/gen/go/worldtest"
	"google.golang.org/protobuf/proto"
)

// level makes Open run as though below Medium integrity, or not, and records what it
// asks the host, answering tab.
func level(t *testing.T, low bool, tab string) *[][]string {
	t.Helper()
	oldBelow, oldAsk, oldRole := Below, askHost, role
	t.Cleanup(func() { Below, askHost, role = oldBelow, oldAsk, oldRole })
	asked := &[][]string{}
	Below = func() bool { return low }
	askHost = func(args ...string) (string, error) {
		*asked = append(*asked, args)
		return tab, nil
	}
	role = func(name string, args ...string) ([]string, error) {
		return append([]string{`C:\ordos\ordos.exe`, name}, args...), nil
	}
	return asked
}

// fakeWorld is a world whose @claude-app is app; refuse is one that must not be asked.
type fakeWorld struct {
	*worldtest.Fake
}

func newWorld(t *testing.T, refuse bool, app string) *fakeWorld {
	return &fakeWorld{worldtest.New(t, func(req proto.Message, _ *lang.CallerFacts) (proto.Message, error) {
		if refuse {
			t.Errorf("the world was asked below Medium: %v", worldtest.Line(req))
			return nil, errors.New("the world refuses a Low client")
		}
		switch r := req.(type) {
		case *lang.OptionShow:
			if !r.GetGlobal() || r.GetName() != appOption {
				t.Errorf("asked for %v", worldtest.Line(r))
			}
			return &lang.Options{Options: []*lang.OptionValue{{Name: appOption, Value: lang.TextValue(app)}}}, nil
		case *lang.TabNew:
			return &lang.TabNewAnswer{Tab: &lang.TabId{Id: 7}, Pane: &lang.PaneId{Id: 9}}, nil
		}
		return nil, worldtest.Failed("spawn asks only OptionShow and TabNew")
	})}
}

// made is the tabs asked for, in order.
func (f *fakeWorld) made() []*lang.TabNew {
	var made []*lang.TabNew
	for _, r := range f.Requests() {
		if w, ok := r.(*lang.TabNew); ok {
			made = append(made, w)
		}
	}
	return made
}

func noWorld(t *testing.T) *lang.World { return newWorld(t, true, "").World }

var tab = Tab{Session: &lang.SessionId{Id: 3}, Dir: `D:\repos\at-claude`, Name: "fix-tabs", Brief: `C:\Users\n\.claude-spawn\fix-tabs-1.md`,
	SpawnedBy: "abc-1", FollowUp: "812", FollowUpFrom: "claude-abc-1"}

// Below Medium, Open asks the spawning session's host to open the tab, through
// at-claude open-window, with the folder, brief, name and follow-up settings, and never
// asks the world.
func TestOpenBelowMediumAsksTheHost(t *testing.T) {
	asked := level(t, true, "@12")
	id, err := Open(context.Background(), noWorld(t), tab)
	if err != nil || id.GetId() != 12 {
		t.Fatal(id, err)
	}
	want := []string{"-session", "abc-1", "-C", `D:\repos\at-claude`, "-prompt-file", `C:\Users\n\.claude-spawn\fix-tabs-1.md`,
		"-name", "fix-tabs", "-followup", "812", "-followup-from", "claude-abc-1"}
	if len(*asked) != 1 || !slices.Equal((*asked)[0], want) {
		t.Fatalf("asked the host %q, want %q", *asked, want)
	}
	unnamed := tab
	unnamed.Name, unnamed.FollowUp, unnamed.FollowUpFrom = "", "", ""
	if _, err := Open(context.Background(), noWorld(t), unnamed); err != nil || slices.Contains((*asked)[1], "-name") {
		t.Fatalf("an unnamed tab: %q %v", (*asked)[1], err)
	}
}

// Below Medium with no spawning session there is no host to ask; a host's answer that
// isn't a tab is an error.
func TestOpenBelowMediumRefusals(t *testing.T) {
	asked := level(t, true, "@12")
	orphan := tab
	orphan.SpawnedBy = ""
	if _, err := Open(context.Background(), noWorld(t), orphan); err == nil || len(*asked) != 0 {
		t.Fatalf("opened with no spawning session: %v %q", err, *asked)
	}
	spawner := tab
	spawner.SpawnerName = "nelsonlaptop's session"
	if _, err := Open(context.Background(), noWorld(t), spawner); err == nil || len(*asked) != 0 {
		t.Fatalf("passed a spawner's name below Medium: %v %q", err, *asked)
	}
	level(t, true, "no tab here")
	if _, err := Open(context.Background(), noWorld(t), tab); err == nil {
		t.Fatal("took an answer that names no tab")
	}
}

// At Medium, Open asks the world for a detached tab in the session, running the
// at-claude role of the world's own executable on the brief, and asks no host.
func TestOpenAtMediumAsksTheWorld(t *testing.T) {
	asked := level(t, false, "@12")
	world := newWorld(t, false, "at-claude")
	id, err := Open(context.Background(), world.World, tab)
	if err != nil || id.GetId() != 7 || len(*asked) != 0 {
		t.Fatal(id, err, *asked)
	}
	if len(world.made()) != 1 {
		t.Fatalf("made %d tabs", len(world.made()))
	}
	made := world.made()[0]
	if made.GetTarget().GetSession().GetId() != 3 || !made.GetDetached() {
		t.Fatalf("opened %v", made)
	}
	p := made.GetProgram()
	wantArgv := []string{`C:\ordos\ordos.exe`, "at-claude", "-prompt-file", tab.Brief, "-name", "fix-tabs"}
	if !slices.Equal(p.GetArgv(), wantArgv) || p.GetWorkingDirectory() != tab.Dir {
		t.Fatalf("program %q in %s, want %q", p.GetArgv(), p.GetWorkingDirectory(), wantArgv)
	}
	// The tab's facts are its options, set before its program starts; none is in its
	// environment.
	want := map[string]string{OptionSpawnBrief: tab.Brief, OptionSpawnedBy: "abc-1", OptionFollowUp: "812", OptionFollowUpFrom: "claude-abc-1"}
	if !maps.Equal(made.GetOptions(), want) || len(p.GetEnvironment()) != 0 {
		t.Fatalf("options %v and environment %v, want options %v", made.GetOptions(), p.GetEnvironment(), want)
	}
	remote := tab
	remote.FollowUp, remote.FollowUpFrom, remote.SpawnerName, remote.SpawnerMode = "", "", "abc", "bypass"
	if _, err := Open(context.Background(), world.World, remote); err != nil {
		t.Fatal(err)
	}
	want = map[string]string{OptionSpawnBrief: tab.Brief, OptionSpawnedBy: "abc-1", OptionSpawnerName: "abc", OptionSpawnerMode: "bypass"}
	if got := world.made()[1].GetOptions(); !maps.Equal(got, want) {
		t.Fatalf("options %v, want %v", got, want)
	}
}

// A world whose tabs don't run at-claude gets no spawned session.
func TestOpenNeedsAtClaude(t *testing.T) {
	level(t, false, "@12")
	world := newWorld(t, false, "claude-code")
	if _, err := Open(context.Background(), world.World, tab); err == nil || len(world.made()) != 0 {
		t.Fatalf("opened in a world without at-claude: %v", err)
	}
}
