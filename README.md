# spawn

Starts a Claude session from a brief in a new background tab of the world: what `/new-window` and a
follow-up's session both do (`strip spawn`, `claude-pane open`,
[AGT-65](https://openproject.home.romaine.life/wp/AGT-65)). The tab runs at-claude, which
every Claude tab is ([HOMECFG-246](https://openproject.home.romaine.life/wp/HOMECFG-246)),
with the brief as its first prompt, read from a file saved under `~/.claude-spawn` and never
typed. Below Medium integrity, as a Low claude's tools run, the world refuses a new tab, so the
session's at-claude host opens it instead (`at-claude open-window`).

- `save_brief(home, stem, prompt, &now)`: writes the brief and returns its path.
- `open(&world, &tab)`: asks the world for the tab, running the world's at-claude role on that brief.

It reads the caller's integrity through
[strip-protocol](https://forgejo.romaine.life/ordos/strip-protocol). It was agent-tools'
`spawn` package until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)); strip and claude-pane import it.

## Using it

The crate `spawn` in `rust/` ([ATT-145](https://openproject.home.romaine.life/wp/ATT-145)).
The Go package it was converted from went with
[ORD-50](https://openproject.home.romaine.life/wp/ORD-50), once no Go program imported it;
v0.1.17 is the last tag with it.

```toml
spawn = { git = "https://forgejo.romaine.life/ordos/spawn", tag = "<this repo's newest tag>" }
```

- `Tab`, with `options()`, and the `OPTION_*` names.
- `save_brief(home, stem, prompt, &now)`: `now` is a `gotime::Time` (Go's `time.Now()` is
  `gotime::Time::now().local()`).
- `open(&world, &tab)`: `world` is anything that is a `spawn::World` (OptionShow and TabNew,
  each error as its text); the language's `at_language::World` is one, and a caller that bounds
  each request in time gives its own. `open_with` takes the process's facts (integrity, how a
  role starts, the host) for a test.

## Testing

`cargo test`, with a fake world; no tab opens.

The comparison with the Go: in a checkout of v0.1.17, the last tag with the Go,
`CMP_DIR=<folder> go test -run TestRecord .` records the Go's answers (compare_test.go: 10
tabs' options, 180 saved briefs, 200 opens, each open's world requests kept with their
answers), then `CMP_DIR=<folder> cargo test --test compare -- --nocapture` here runs each
through the Rust, replays every open against the recorded answers, compares each request it
sends with the Go's, and fails on any difference. Windows and Linux record their own.

## Shipping

A library: the `release-module` topic tags each merge that changes the code, and a user takes
the crate by that tag.
