// Starts a Claude session from a brief in a new background tab of the world (ix/spawn, ORD-129):
// what /new-window and a follow-up's session both do (strip spawn, claude-pane open, AGT-65). The
// tab runs claude-harness, which every Claude tab is (HOMECFG-246), with the brief as its first
// prompt, read from a file saved under ~/.claude-spawn and never typed. The C port of the Rust crate; the Rust is in this
// repository's history.
#ifndef SPAWN_H
#define SPAWN_H

#include <base.h>
#include <language.h>
#include <sessions/calls.h>
#include <stdint.h>

// One session to start. Every str is borrowed.
struct spawn_tab {
    // The session the tab opens in; has_session false for none.
    uint32_t session;
    bool has_session;
    // The folder the session starts in (spawn_folder's).
    str dir;
    // The session's name from its first moment (ATC-190); empty lets claude-harness name it.
    str name;
    // The saved prompt file, from spawn_save_brief.
    str brief;
    // The session that started it, kept as its origin (HOMECFG-181).
    str spawned_by;
    // The spawning session's name and permission mode, for a tab opened for another PC's
    // session.
    str spawner_name;
    str spawner_mode;
    // A follow-up's work package (strip spawn) and the session that filed it.
    str follow_up;
    str follow_up_from;
    // The repo (<owner>/<repo>) it works on in a workspace of its own in the home cluster; empty for a session of this PC.
    str workspace;
    // Its tools run on this PC, also while new sessions get a workspace by themselves.
    bool here;
    // The session it goes on with, the brief its next message; empty for a new one.
    str resume;
    // The client switched to the tab once it has drawn, for one the person at it asked for; empty: it opens in the
    // background.
    str show_to;
};

// The new tab's facts, set as its options by the TabNew that opens it, before its program starts,
// and read by the session in it from its own pane, which the world answers (language-and-tools 3:
// tools read no environment).
#define SPAWN_OPTION_SPAWN_BRIEF "@at-spawn-brief"
#define SPAWN_OPTION_SPAWNED_BY "@at-spawned-by"
#define SPAWN_OPTION_SPAWNER_NAME "@at-spawner-name"
#define SPAWN_OPTION_SPAWNER_MODE "@at-spawner-mode"
#define SPAWN_OPTION_FOLLOW_UP "@at-followup"
#define SPAWN_OPTION_FOLLOW_UP_FROM "@at-followup-from"

// The option naming the app every Claude tab runs.
#define SPAWN_APP_OPTION "@claude-app"

// The tab's facts as the options its TabNew sets, into out (empty, from a): each one given, and
// the brief always. Given back with spawn_options_drop.
void spawn_tab_options(const struct spawn_tab *t, struct allocator *a, struct lang_pairs *out);
void spawn_options_drop(struct allocator *a, struct lang_pairs *options);

// The folder a session asked for on dir starts in, appended: dir itself; for one of ix's repos by its name
// (<owner>/<repo>) the one ix/git gives for it (ixgit_start_in); for no dir the repos' folder.
// A folder that isn't there is refused, so nobody waits for a session that can't start.
STATUS enum status spawn_folder(str dir, struct buf *folder, struct error *err);

// Writes prompt to <home>/.claude-spawn/<stem>-<stamp>.md, where a spawned session's starting
// prompt is kept (claude-transcripts recognises a launch by it), and appends the file to out. The
// stamp is now (Unix seconds) at utc_offset seconds east, as Go's "20060102-150405" writes it
// (platform_utc_offset(now) for this PC's zone).
STATUS enum status spawn_save_brief(str home, str stem, str prompt, int64_t now, int32_t utc_offset, struct buf *out,
                                    struct error *err);

// What spawn_open asks of the world: calls on the core through an app's line (spawn_world_of), or a caller's own (a
// test's). An error is its text.
struct spawn_world {
    // A global session option's own text, appended to out; nothing for none.
    enum status (*option)(void *context, str name, struct buf *out, struct error *err);
    // A tab opened as how says; its id into *tab.
    enum status (*tab_open)(void *context, const struct sessions_call_tab *how, uint32_t *tab, struct error *err);
    void *context;
};
// The world as an app's line to the core asks it (sessions_core_line_current); line stays the caller's.
struct spawn_world spawn_world_of(struct sessions_door_line *line);

// Opens the tab, in the background unless show_to names who is to see it, and sets *tab to it: its pane runs
// claude-harness's window typed (ClaudeHarnessWindow: the folder, the brief as its first message, the name), never
// claude-harness's name and words.
STATUS enum status spawn_open(const struct spawn_world *world, const struct spawn_tab *t, uint32_t *tab,
                              struct error *err);

// A decimal uint32 as Go's strconv.ParseUint(s, 10, 32) takes one: digits only, no sign (base's
// decimal_parse_u64 with UINT32_MAX).
bool spawn_parse_u32(str s, uint32_t *out);

#endif
