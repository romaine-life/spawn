# spawn

Starts a Claude session from a brief in a new background tmux window: what `/new-window` and a
follow-up's session both do (`tmux-strip spawn`, `claude-pane open`,
[AGT-65](https://openproject.home.romaine.life/wp/AGT-65)). The window runs at-claude, which
every Claude window is ([HOMECFG-246](https://openproject.home.romaine.life/wp/HOMECFG-246)),
with the brief as its first prompt, read from a file saved under `~/.claude-spawn` and never
typed. Below Medium integrity, as a Low claude's tools run, tmux refuses a new window, so the
session's at-claude host opens it instead (`at-claude open-window`).

- `SaveBrief(home, stem, prompt, now)`: writes the brief and returns its path.
- `Open(tmux, window)`: opens the window running at-claude on that brief.

It reads the caller's integrity through
[strip-protocol](https://forgejo.romaine.life/romaine-life/strip-protocol). It was agent-tools'
`spawn` package until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)); tmux-strip and claude-pane import it.

## Using it

```text
require forgejo.romaine.life/romaine-life/spawn v0.1.0
```

## Testing

`go test ./...`, with a fake tmux; no window opens.

## Shipping

A library: the `release-module` topic in
[pipeline-templates](https://forgejo.romaine.life/romaine-life/pipeline-templates)' `fleet.json`
tags each merge that changes the code, and every fleet repository whose `go.mod` requires it
gets a take-up. Forgejo pushes it to its public GitHub copy, which `proxy.golang.org` serves to
builds outside CI.
