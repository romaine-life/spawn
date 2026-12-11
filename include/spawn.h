// Starts a Claude session from a brief in a new background tab of the world (ix/spawn, ORD-129):
// what /new-window and a follow-up's session both do (strip spawn, claude-pane open, AGT-65). The
// tab runs claude-harness, which every Claude tab is (HOMECFG-246), with the brief as its first
// prompt, read from a file saved under ~/.claude-spawn and never typed. Below Medium integrity, as
// a Low claude's tools run, the world refuses a new tab, so the session's claude-harness host opens
// it instead (claude-harness open-window). The C port of the Rust crate; the Rust is in this
// repository's history.
#ifndef SPAWN_H
#define SPAWN_H

#include <base.h>
#include <language.h>
#include <stdint.h>

// One session to start. Every str is borrowed.
struct spawn_tab {
    // The session the tab opens in; has_session false for none.
    uint32_t session;
    bool has_session;
    // The folder the session starts in.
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
    // A follow-up's work package (strip spawn) and the session that filed it: the only facts a
    // tab opened for a session below Medium takes.
    str follow_up;
    str follow_up_from;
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

// Writes prompt to <home>/.claude-spawn/<stem>-<stamp>.md, where a spawned session's starting
// prompt is kept (claude-transcripts recognises a launch by it), and appends the file to out. The
// stamp is now (Unix seconds) at utc_offset seconds east, as Go's "20060102-150405" writes it
// (platform_utc_offset(now) for this PC's zone).
STATUS enum status spawn_save_brief(str home, str stem, str prompt, int64_t now, int32_t utc_offset, struct buf *out,
                                    struct error *err);

// What spawn_open asks of a world: a connection from the language's client (spawn_world_of), or
// a caller's own (one that bounds each request in time, or a test's). An error is its text. The
// answers are the caller's, freed with lang_free.
struct spawn_world {
    enum status (*option_show)(void *context, const struct lang_option_show *r, struct lang_options **answer,
                               struct error *err);
    enum status (*tab_new)(void *context, const struct lang_tab_new *r, struct lang_tab_new_answer **answer,
                           struct error *err);
    void *context;
};
// The world w as spawn asks it; w stays the caller's.
struct spawn_world spawn_world_of(struct lang_world *w);

// What spawn_open_with takes from the process it runs in; a test gives its own.
struct spawn_process {
    // Whether this process runs below Medium integrity, as a Low claude's tools do.
    bool (*below)(void *context);
    // The argv that starts role name with args, appended to argv (from a): this build's ix.exe
    // with the role first, never a name looked up on PATH nor the link this process was started
    // by (ix.md 2.1, lang_self_file).
    enum status (*role)(void *context, str name, const str *args, size_t count, struct allocator *a,
                        struct lang_strs *argv, struct error *err);
    // Runs `claude-harness open-window` with args and appends what it printed, trimmed, to out.
    enum status (*ask_host)(void *context, const str *args, size_t count, struct buf *out, struct error *err);
    void *context;
};

// Opens the tab, in the background, and sets *tab to it. Below Medium integrity it asks the
// session's host to, and the world isn't asked.
STATUS enum status spawn_open(const struct spawn_world *world, const struct spawn_tab *t, uint32_t *tab,
                              struct error *err);
// spawn_open with the process's facts given.
STATUS enum status spawn_open_with(const struct spawn_world *world, const struct spawn_tab *t,
                                   const struct spawn_process *p, uint32_t *tab, struct error *err);

// This process's facts, which spawn_open uses: whether it runs below Medium integrity
// (platform_own_integrity); the argv that starts a role in this build; and the host's answer,
// which the C port can't ask for (ORD-166: starting an outsider and reading its output is
// claude-harness's and ix/shell's alone), so it fails saying so.
bool spawn_below(void *context);
STATUS enum status spawn_role(void *context, str name, const str *args, size_t count, struct allocator *a,
                              struct lang_strs *argv, struct error *err);
STATUS enum status spawn_ask_host(void *context, const str *args, size_t count, struct buf *out, struct error *err);

// A decimal uint32 as Go's strconv.ParseUint(s, 10, 32) takes one: digits only, no sign.
bool spawn_parse_u32(str s, uint32_t *out);

#endif
