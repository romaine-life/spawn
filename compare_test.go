package spawn

// The Go's answers for the Rust crate's comparison (rust/tests/compare.rs, ATT-145): with
// CMP_DIR set, TestRecord writes every case and what the Go did with it to
// $CMP_DIR/spawn.json; without it, it does nothing. Open's world is a worldtest fake, and
// every request it was sent is kept with its answer, so the Rust is replayed against the
// same answers and its requests compared with these.

import (
	"context"
	"encoding/base64"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	lang "forgejo.romaine.life/ordos/language/gen/go"
	"forgejo.romaine.life/ordos/language/gen/go/worldtest"
	"google.golang.org/protobuf/proto"
)

type cmpTab struct {
	Session      *uint32 `json:"session"`
	Dir          string  `json:"dir"`
	Name         string  `json:"name"`
	Brief        string  `json:"brief"`
	SpawnedBy    string  `json:"spawnedBy"`
	SpawnerName  string  `json:"spawnerName"`
	SpawnerMode  string  `json:"spawnerMode"`
	FollowUp     string  `json:"followUp"`
	FollowUpFrom string  `json:"followUpFrom"`
}

func (c cmpTab) tab() Tab {
	t := Tab{Dir: c.Dir, Name: c.Name, Brief: c.Brief, SpawnedBy: c.SpawnedBy, SpawnerName: c.SpawnerName,
		SpawnerMode: c.SpawnerMode, FollowUp: c.FollowUp, FollowUpFrom: c.FollowUpFrom}
	if c.Session != nil {
		t.Session = &lang.SessionId{Id: *c.Session}
	}
	return t
}

// cmpCall is one request the world was sent: its kind, its message and the answer's, each
// as protobuf bytes in base64, or the error it answered.
type cmpCall struct {
	Kind    string `json:"kind"`
	Request string `json:"request"`
	Answer  string `json:"answer,omitempty"`
	Error   string `json:"error,omitempty"`
}

func b64(m proto.Message) string {
	b, err := proto.MarshalOptions{Deterministic: true}.Marshal(m)
	if err != nil {
		panic(err)
	}
	return base64.StdEncoding.EncodeToString(b)
}

func cmpTabs() []cmpTab {
	three := uint32(3)
	base := cmpTab{Session: &three, Dir: `D:\repos\at-claude`, Name: "fix-tabs", Brief: `C:\Users\n\.claude-spawn\fix-tabs-1.md`,
		SpawnedBy: "abc-1", FollowUp: "812", FollowUpFrom: "claude-abc-1"}
	var tabs []cmpTab
	add := func(f func(*cmpTab)) {
		t := base
		f(&t)
		tabs = append(tabs, t)
	}
	add(func(*cmpTab) {})
	add(func(t *cmpTab) { t.Session = nil })
	add(func(t *cmpTab) { t.Name, t.FollowUp, t.FollowUpFrom = "", "", "" })
	add(func(t *cmpTab) { t.SpawnedBy = "" })
	add(func(t *cmpTab) { t.SpawnerName, t.SpawnerMode, t.FollowUp, t.FollowUpFrom = "abc", "bypass", "", "" })
	add(func(t *cmpTab) { t.SpawnerMode = "prompting" })
	add(func(t *cmpTab) { t.FollowUpFrom = "" })
	add(func(t *cmpTab) { t.Dir, t.Brief, t.Name = "", "", "" })
	add(func(t *cmpTab) { t.Name, t.Brief = "naïve tab", `C:\Users\n\.claude-spawn\naïve tab-2.md` })
	zero := uint32(0)
	add(func(t *cmpTab) { t.Session = &zero })
	return tabs
}

// cmpWorld is a world whose @claude-app answer and TabNew answer are the case's, keeping each
// request with its answer.
func cmpWorld(t *testing.T, app string, tabErr bool, calls *[]cmpCall) *lang.World {
	return worldtest.New(t, func(req proto.Message, _ *lang.CallerFacts) (proto.Message, error) {
		var answer proto.Message
		var err error
		kind := string(req.ProtoReflect().Descriptor().Name())
		switch req.(type) {
		case *lang.OptionShow:
			switch app {
			case "<error>":
				err = worldtest.Failed("the world fails OptionShow")
			case "<none>":
				answer = &lang.Options{}
			case "<number>":
				answer = &lang.Options{Options: []*lang.OptionValue{{Name: appOption, Value: lang.NumberValue(4)}}}
			case "<other name>":
				answer = &lang.Options{Options: []*lang.OptionValue{{Name: "@claude-apps", Value: lang.TextValue("at-claude")}}}
			default:
				answer = &lang.Options{Options: []*lang.OptionValue{{Name: appOption, Value: lang.TextValue(app)}}}
			}
		case *lang.TabNew:
			if tabErr {
				err = worldtest.NotFound("no session $3")
			} else {
				answer = &lang.TabNewAnswer{Tab: &lang.TabId{Id: 7}, Pane: &lang.PaneId{Id: 9}}
			}
		default:
			err = worldtest.Failed("spawn asks only OptionShow and TabNew")
		}
		c := cmpCall{Kind: kind, Request: b64(req)}
		if err != nil {
			c.Error = err.Error()
		} else {
			c.Answer = b64(answer)
		}
		*calls = append(*calls, c)
		return answer, err
	}).World
}

func TestRecord(t *testing.T) {
	dir := os.Getenv("CMP_DIR")
	if dir == "" {
		t.Skip("CMP_DIR not set")
	}
	type optionsCase struct {
		Tab     cmpTab            `json:"tab"`
		Options map[string]string `json:"options"`
	}
	type briefCase struct {
		Home    string `json:"home"`
		Stem    string `json:"stem"`
		Prompt  string `json:"prompt"`
		Unix    int64  `json:"unix"`
		File    string `json:"file"`
		Content string `json:"content"`
		Error   string `json:"error"`
	}
	type openCase struct {
		Below   bool       `json:"below"`
		Tab     cmpTab     `json:"tab"`
		Host    string     `json:"host"`
		HostErr string     `json:"hostError"`
		Calls   []cmpCall  `json:"calls"`
		Asked   [][]string `json:"asked"`
		ID      uint32     `json:"id"`
		Error   string     `json:"error"`
	}
	var out struct {
		Options []optionsCase `json:"options"`
		Briefs  []briefCase   `json:"briefs"`
		Opens   []openCase    `json:"opens"`
	}
	for _, c := range cmpTabs() {
		out.Options = append(out.Options, optionsCase{c, c.tab().Options()})
	}

	// SaveBrief, in a home of the case's own; the file is recorded under the home.
	root := t.TempDir()
	notDir := filepath.Join(root, "a-file")
	os.WriteFile(notDir, nil, 0o644)
	n := 0
	for _, home := range []string{"home", "a-file", "deep/er"} {
		for _, stem := range []string{"fix-tabs", "", "a/b", "naïve name", "x.md"} {
			for _, prompt := range []string{"do it", "", "line one\r\nline two\n", "ünïcode ✓"} {
				for _, unix := range []int64{1796500807, 1783200000, 0} {
					n++
					h := filepath.Join(root, home)
					if home == "home" || home == "deep/er" {
						h = filepath.Join(root, home, strings.Repeat("x", n%3))
					}
					c := briefCase{Home: h, Stem: stem, Prompt: prompt, Unix: unix}
					file, err := SaveBrief(h, stem, prompt, time.Unix(unix, 0))
					c.File = file
					if err != nil {
						c.Error = err.Error()
					} else {
						data, _ := os.ReadFile(file)
						c.Content = string(data)
					}
					// The Rust runs in a root of its own: the root is named, not written.
					for _, s := range []*string{&c.Home, &c.File, &c.Error} {
						*s = strings.ReplaceAll(*s, root, "<ROOT>")
					}
					out.Briefs = append(out.Briefs, c)
				}
			}
		}
	}

	// Open: through the world at Medium, through the host below it.
	oldBelow, oldAsk, oldRole := Below, askHost, role
	defer func() { Below, askHost, role = oldBelow, oldAsk, oldRole }()
	role = func(name string, args ...string) ([]string, error) {
		return append([]string{`C:\ordos\ordos.exe`, name}, args...), nil
	}
	for _, c := range cmpTabs() {
		for _, app := range []string{"at-claude", "claude-code", "", "<none>", "<number>", "<other name>", "<error>"} {
			for _, tabErr := range []bool{false, true} {
				if app != "at-claude" && tabErr {
					continue
				}
				oc := openCase{Tab: c, Host: "@99"}
				Below = func() bool { return false }
				askHost = func(args ...string) (string, error) { oc.Asked = append(oc.Asked, args); return "@99", nil }
				id, err := Open(context.Background(), cmpWorld(t, app, tabErr, &oc.Calls), c.tab())
				oc.ID = id.GetId()
				if err != nil {
					oc.Error = err.Error()
				}
				out.Opens = append(out.Opens, oc)
			}
		}
		for _, host := range []string{"@12", "@0", "12", "@x", "@4294967295", "@4294967296", "@+5", "@-1", "@ 5", "@", "", "<error>"} {
			oc := openCase{Below: true, Tab: c, Host: host}
			Below = func() bool { return true }
			askHost = func(args ...string) (string, error) {
				oc.Asked = append(oc.Asked, args)
				if host == "<error>" {
					oc.HostErr = "at-claude open-window: exit status 1 no host"
					return "", errors.New(oc.HostErr)
				}
				return host, nil
			}
			id, err := Open(context.Background(), cmpWorld(t, "at-claude", false, &oc.Calls), c.tab())
			oc.ID = id.GetId()
			if err != nil {
				oc.Error = err.Error()
			}
			out.Opens = append(out.Opens, oc)
		}
	}
	data, err := json.Marshal(out)
	if err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(dir, "spawn.json"), data, 0o644); err != nil {
		t.Fatal(err)
	}
	t.Logf("%d options, %d briefs and %d opens recorded", len(out.Options), len(out.Briefs), len(out.Opens))
}
