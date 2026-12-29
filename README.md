# spawn

Starts a Claude session from a brief in a new background tab of the world: what `/new-window` and a
follow-up's session both do (`strip spawn`, `claude-pane open`,
[AGT-65](https://openproject.home.romaine.life/wp/AGT-65)). The tab runs claude-harness, which
every Claude tab is ([HOMECFG-246](https://openproject.home.romaine.life/wp/HOMECFG-246)),
with the brief as its first prompt, read from a file saved under `~/.claude-spawn` and never
typed.

In C (ported from Rust in ORD-129), the world component `ix/spawn`, prefix `spawn_`, its API in
[`include/spawn.h`](include/spawn.h). The Rust is in this repository's history. It was
agent-tools' `spawn` package until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)); strip and claude-pane use it.

- `spawn_folder(dir, &folder, &err)`: the folder it starts in: `dir`, or for one of ix's repos by its name
  (`ix/git`) the one ix/git gives for it (`ixgit_start_in`: no file is written). A folder that isn't there is refused.
- `spawn_save_brief(home, stem, prompt, now, utc_offset, &file, &err)`: writes the brief and
  appends its path.
- `spawn_open(&world, &tab, &id, &err)`: asks the world for the tab, holding claude-harness's window
  on that brief as a typed run (`ClaudeHarnessWindow`, SES-1020), never its name and words. It opens in the
  background, unless `show_to` names the client to switch to it: one the person there asked for by a key.
  `spawn_world_of(line)` makes a `struct spawn_world` of an app's line to the core, whose calls it
  makes; a test gives its own.

## Using it

Name `ix/spawn` in a component's `uses`, and include `<spawn.h>`:

```c
struct spawn_tab tab = {.session = 3, .has_session = true, .dir = STR("D:\\repos\\x"), .brief = buf_str(&file)};
struct spawn_world world = spawn_world_of(sessions_core_line_current());
uint32_t id = 0;
struct error err;
if (spawn_open(&world, &tab, &id, &err) != status_ok) {
    // err says why
}
```

| Rust | C |
| --- | --- |
| `Tab`, `Tab::options` | `struct spawn_tab`, `spawn_tab_options` (given back with `spawn_options_drop`) |
| `OPTION_*`, `APP_OPTION` | `SPAWN_OPTION_*`, `SPAWN_APP_OPTION` |
| `save_brief(home, stem, prompt, &now)` | `spawn_save_brief(home, stem, prompt, now, utc_offset, &out, &err)` |
| `World`, `impl World for lang::World` | `struct spawn_world`, `spawn_world_of` |
| `Process`, `open`, `open_with` | `spawn_open` (the tab holds a typed run, so there is no process to give) |
| `role` | none: every tab opened holds its app's run, typed (strip's checker opens claude-harness's window so) |
| `parse_u32` | `spawn_parse_u32` |

## What differs from the Rust

- The brief's folder and file are made through ix/platform, which takes no modes: the Rust asked
  for 0700 and 0600, which only Unix kept.
- `%q` in the two messages that quote is written for bytes: every byte from 0x80 is kept as it
  is, where Go escapes a broken or unprintable character.

## Testing

ix/builder builds it and runs its tests under ASan and UBSan, with a leak check at exit:

```powershell
genesis part ix/spawn:<branch>   # from a pushed branch
```

The tests are the Rust's, on a fake world that keeps what it was asked; no tab opens. Windows
and Linux CI run the C suite: the build and tests under the sanitizers, clang-tidy and c-checker.

## Shipping

Until the C world is born no release is published from this repository (kb
`c-world-birth-playbook`); Rust users keep the last Rust tag.
