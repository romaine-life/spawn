# spawn

Starts a Claude session from a brief in a new background tab of the world: what `/new-window` and a
follow-up's session both do (`strip spawn`, `claude-pane open`,
[AGT-65](https://openproject.home.romaine.life/wp/AGT-65)). The tab runs at-claude, which
every Claude tab is ([HOMECFG-246](https://openproject.home.romaine.life/wp/HOMECFG-246)),
with the brief as its first prompt, read from a file saved under `~/.claude-spawn` and never
typed. Below Medium integrity, as a Low claude's tools run, the world refuses a new tab, so the
session's at-claude host opens it instead (`at-claude open-window`).

- `SaveBrief(home, stem, prompt, now)`: writes the brief and returns its path.
- `Open(ctx, world, tab)`: asks the world (a connection from the language's generated Go client) for the tab, running the world's at-claude role on that brief.

It reads the caller's integrity through
[strip-protocol](https://forgejo.romaine.life/ordos/strip-protocol). It was agent-tools'
`spawn` package until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)); strip and claude-pane import it.

## Using it

```text
require forgejo.romaine.life/ordos/spawn v0.1.0
```

## Rust

The same in Rust: the crate `spawn` in `rust/`
([ATT-145](https://openproject.home.romaine.life/wp/ATT-145)), which the Rust claude-pane
takes. The Go stays beside it while tmux-strip's Go imports it.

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

`go test ./...`, with a fake world; no tab opens. `cargo test` likewise.

The comparison with the Go: `CMP_DIR=<folder> go test -run TestRecord .` records the Go's
answers (compare_test.go: 10 tabs' options, 180 saved briefs, 200 opens, each open's world
requests kept with their answers), then `CMP_DIR=<folder> cargo test --test compare -- --nocapture`
runs each through the Rust, replays every open against the recorded answers, compares each
request it sends with the Go's, and fails on any difference. Windows and Linux record their own.

## Shipping

A library: the `release-module` topic in
[pipeline-templates](https://forgejo.romaine.life/romaine-life/pipeline-templates)' `fleet.json`
tags each merge that changes the code, and every fleet repository whose `go.mod` requires it
gets a take-up. Forgejo pushes it to its public GitHub copy, which `proxy.golang.org` serves to
builds outside CI.
