// The Rust crate's lib.rs, carried over: a tab's options, the saved brief, and the tab opened by
// the world, or by the session's claude-harness host below Medium integrity.
#include "spawn.h"

#include <platform.h>

void spawn_tab_options(const struct spawn_tab *t, struct allocator *a, struct lang_pairs *out) {
    lang_pairs_set(a, out, STR(SPAWN_OPTION_SPAWN_BRIEF), t->brief);
    const struct {
        str name;
        str value;
    } given[] = {
        {STR(SPAWN_OPTION_SPAWNED_BY), t->spawned_by},
        {STR(SPAWN_OPTION_SPAWNER_NAME), t->spawner_name},
        {STR(SPAWN_OPTION_SPAWNER_MODE), t->spawner_mode},
        {STR(SPAWN_OPTION_FOLLOW_UP), t->follow_up},
        {STR(SPAWN_OPTION_FOLLOW_UP_FROM), t->follow_up_from},
    };
    for (size_t i = 0; i < sizeof given / sizeof given[0]; i++) {
        if (given[i].value.len > 0) {
            lang_pairs_set(a, out, given[i].name, given[i].value);
        }
    }
}

void spawn_options_drop(struct allocator *a, struct lang_pairs *options) {
    for (size_t i = 0; i < options->len; i++) {
        lang_str_drop(a, &options->items[i].key);
        lang_str_drop(a, &options->items[i].value);
    }
    if (options->items != nullptr) {
        ALLOC_DROP(a, options->items, options->len);
    }
    *options = (struct lang_pairs){0};
}

// ---- the brief

// The civil date of a day counted from 1970-01-01 (Howard Hinnant's civil_from_days).
static void civil_from_days(int64_t days, int64_t *year, int *month, int *day) {
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    int64_t doe = days - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    *day = (int)(doy - (153 * mp + 2) / 5 + 1);
    *month = (int)(mp < 10 ? mp + 3 : mp - 9);
    *year = yoe + era * 400 + (*month <= 2 ? 1 : 0);
}

// now at utc_offset as Go's "20060102-150405" writes it, appended to out.
static void stamp(int64_t now, int32_t utc_offset, struct buf *out) {
    int64_t t = now + utc_offset;
    int64_t days = t >= 0 ? t / 86400 : -((-t + 86399) / 86400);
    int64_t secs = t - days * 86400;
    int64_t year = 0;
    int month = 0;
    int day = 0;
    civil_from_days(days, &year, &month, &day);
    buf_format(out, "%04lld%02d%02d-%02d%02d%02d", (long long)year, month, day, (int)(secs / 3600),
               (int)(secs / 60 % 60), (int)(secs % 60));
}

STATUS enum status spawn_save_brief(str home, str stem, str prompt, int64_t now, int32_t utc_offset, struct buf *out,
                                    struct error *err) {
    struct allocator *a = alloc_heap();
    struct buf dir;
    struct buf name;
    struct buf file;
    struct buf text;
    buf_init(&dir, a);
    buf_init(&name, a);
    buf_init(&file, a);
    buf_init(&text, a);
    platform_path_join(&dir, home, STR(".claude-spawn"));
    enum status s = platform_dir_create_all(buf_str(&dir), err);
    if (s == status_ok) {
        buf_put(&name, stem);
        buf_put_byte(&name, '-');
        stamp(now, utc_offset, &name);
        buf_put(&name, STR(".md"));
        platform_path_join(&file, buf_str(&dir), buf_str(&name));
        buf_put(&text, prompt);
        buf_put_byte(&text, '\n');
        s = platform_file_write(buf_str(&file), buf_str(&text), err);
    }
    if (s == status_ok) {
        buf_put(out, buf_str(&file));
    }
    buf_drop(&text);
    buf_drop(&file);
    buf_drop(&name);
    buf_drop(&dir);
    return s;
}

// ---- the world

STATUS static enum status world_option_show(void *context, const struct lang_option_show *r, struct lang_options **answer,
                                     struct error *err) {
    struct lang_world_error werr;
    if (lang_world_option_show(context, r, answer, &werr) != status_ok) {
        *err = werr.text;
        return status_failed;
    }
    return status_ok;
}

STATUS static enum status world_tab_new(void *context, const struct lang_tab_new *r, struct lang_tab_new_answer **answer,
                                 struct error *err) {
    struct lang_world_error werr;
    if (lang_world_tab_new(context, r, answer, &werr) != status_ok) {
        *err = werr.text;
        return status_failed;
    }
    return status_ok;
}

struct spawn_world spawn_world_of(struct lang_world *w) {
    return (struct spawn_world){.option_show = world_option_show, .tab_new = world_tab_new, .context = w};
}

// ---- the process

bool spawn_below(void *context) {
    (void)context;
    return platform_own_integrity() < PLATFORM_INTEGRITY_MEDIUM;
}

STATUS enum status spawn_role(void *context, str name, const str *args, size_t count, struct allocator *a,
                              struct lang_strs *argv, struct error *err) {
    (void)context;
    struct buf exe;
    struct buf file;
    buf_init(&exe, alloc_heap());
    buf_init(&file, alloc_heap());
    // This build's ix.exe with the role first: the words of a role call, which the tab starts in
    // process in a native pane (spawn_open_with's -N).
    struct error why;
    enum status s = platform_current_exe(&exe, &why);
    if (s == status_ok) {
        s = lang_self_file(buf_str(&exe), &file, &why);
    }
    if (s != status_ok) {
        error_set(err, "starting %.*s: %.*s", (int)name.len, name.ptr, (int)error_text(&why).len,
                  error_text(&why).ptr);
    }
    if (s == status_ok) {
        lang_strs_push(a, argv, buf_str(&file));
        lang_strs_push(a, argv, name);
        for (size_t i = 0; i < count; i++) {
            lang_strs_push(a, argv, args[i]);
        }
    }
    buf_drop(&file);
    buf_drop(&exe);
    return s;
}

STATUS enum status spawn_ask_host(void *context, const str *args, size_t count, struct buf *out, struct error *err) {
    (void)context;
    (void)args;
    (void)count;
    (void)out;
    // Not ported (ORD-166): the Rust ran at-claude open-window and read what it printed, and
    // starting an outsider and reading its output is claude-harness's and ix/shell's alone.
    error_set(err, "claude-harness open-window: below Medium integrity the spawning session's claude-harness host "
                   "opens the tab, and asking it isn't in the C port (ORD-166)");
    return status_failed;
}

// ---- opening the tab

// s as Go's %q writes it, appended to out: printable ASCII as it is, the usual escapes, other
// control bytes as \x; bytes from 0x80 as they are.
static void go_quote(str s, struct buf *out) {
    buf_put_byte(out, '"');
    for (size_t i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        switch (c) {
        case '"':
            buf_put(out, STR("\\\""));
            break;
        case '\\':
            buf_put(out, STR("\\\\"));
            break;
        case '\a':
            buf_put(out, STR("\\a"));
            break;
        case '\b':
            buf_put(out, STR("\\b"));
            break;
        case '\f':
            buf_put(out, STR("\\f"));
            break;
        case '\n':
            buf_put(out, STR("\\n"));
            break;
        case '\r':
            buf_put(out, STR("\\r"));
            break;
        case '\t':
            buf_put(out, STR("\\t"));
            break;
        case '\v':
            buf_put(out, STR("\\v"));
            break;
        default:
            if (c < 0x20 || c == 0x7F) {
                buf_format(out, "\\x%02x", c);
            } else {
                buf_put_byte(out, (char)c);
            }
            break;
        }
    }
    buf_put_byte(out, '"');
}

bool spawn_parse_u32(str s, uint32_t *out) {
    if (s.len == 0) {
        return false;
    }
    uint64_t v = 0;
    for (size_t i = 0; i < s.len; i++) {
        char c = s.ptr[i];
        if (c < '0' || c > '9') {
            return false;
        }
        v = v * 10 + (uint64_t)(c - '0');
        if (v > UINT32_MAX) {
            return false;
        }
    }
    *out = (uint32_t)v;
    return true;
}

// Has the claude-harness host of the session that spawns the tab open it: the host checks the
// request and runs claude-pane at its own level, which opens it through the world as spawn_open
// does there, in the host's own session, which is the spawner's, so the session isn't sent. The
// spawner is the session the host is found by, and a follow-up's facts are the only ones it
// passes on.
STATUS static enum status through_host(const struct spawn_tab *t, const struct spawn_process *p, uint32_t *tab,
                                struct error *err) {
    if (t->spawned_by.len == 0) {
        error_set(err, "below Medium integrity the spawning session's claude-harness opens the tab, and no spawning "
                       "session is named to find it by");
        return status_failed;
    }
    if (t->spawner_name.len > 0 || t->spawner_mode.len > 0) {
        error_set(err, "below Medium integrity a new tab takes only a follow-up's facts, not a spawner's name or mode");
        return status_failed;
    }
    str args[12] = {STR("-session"), t->spawned_by, STR("-C"), t->dir, STR("-prompt-file"), t->brief};
    size_t count = 6;
    const struct {
        str flag;
        str value;
    } given[] = {
        {STR("-name"), t->name},
        {STR("-followup"), t->follow_up},
        {STR("-followup-from"), t->follow_up_from},
    };
    for (size_t i = 0; i < sizeof given / sizeof given[0]; i++) {
        if (given[i].value.len > 0) {
            args[count++] = given[i].flag;
            args[count++] = given[i].value;
        }
    }
    struct buf said;
    buf_init(&said, alloc_heap());
    enum status s = p->ask_host(p->context, args, count, &said, err);
    if (s == status_ok) {
        str answer = buf_str(&said);
        uint32_t id = 0;
        if (answer.len > 0 && answer.ptr[0] == '@' && spawn_parse_u32(str_slice(answer, 1, answer.len - 1), &id)) {
            *tab = id;
        } else {
            struct buf q;
            buf_init(&q, alloc_heap());
            go_quote(answer, &q);
            error_set(err, "claude-harness open-window printed %.*s, not a tab", (int)q.len, q.ptr);
            buf_drop(&q);
            s = status_failed;
        }
    }
    buf_drop(&said);
    return s;
}

// The app the world's options name: a text value, as the Go's GetText reads it; empty for any
// other kind or none.
static str app_of(const struct lang_options *options) {
    for (size_t i = 0; i < options->options.len; i++) {
        const struct lang_option_value *o = &options->options.items[i];
        if (str_eq(o->name, STR(SPAWN_APP_OPTION))) {
            const str *text = o->value == nullptr ? nullptr : lang_value_get_text(o->value);
            return text == nullptr ? STR("") : *text;
        }
    }
    return STR("");
}

STATUS enum status spawn_open_with(const struct spawn_world *world, const struct spawn_tab *t,
                                   const struct spawn_process *p, uint32_t *tab, struct error *err) {
    if (p->below(p->context)) {
        return through_host(t, p, tab, err);
    }
    if (!t->has_session) {
        error_set(err, "no session to open the tab in");
        return status_failed;
    }
    struct allocator *a = alloc_heap();
    struct lang_options *options = nullptr;
    struct lang_option_show show = {
        .global = true, .name = STR(SPAWN_APP_OPTION), .has_name = true, .quiet = true};
    if (world->option_show(world->context, &show, &options, err) != status_ok) {
        return status_failed;
    }
    str app = app_of(options);
    if (!str_eq(app, STR("claude-harness"))) {
        struct buf q;
        buf_init(&q, a);
        go_quote(app, &q);
        error_set(err, "the world's " SPAWN_APP_OPTION " is %.*s: a spawned session runs in claude-harness", (int)q.len,
                  q.ptr);
        buf_drop(&q);
        lang_free(a, &lang_options_desc, options);
        return status_failed;
    }
    lang_free(a, &lang_options_desc, options);
    str args[4] = {STR("-prompt-file"), t->brief};
    size_t count = 2;
    if (t->name.len > 0) {
        args[count++] = STR("-name");
        args[count++] = t->name;
    }
    struct lang_program program = {.working_directory = t->dir};
    if (p->role(p->context, STR("claude-harness"), args, count, a, &program.argv, err) != status_ok) {
        lang_strs_drop(a, &program.argv);
        return status_failed;
    }
    struct lang_session_id session = {.id = t->session};
    struct lang_target target = {0};
    lang_target_set_session(&target, &session);
    // A native pane (-N): claude-harness runs in the world's process and draws on the pane's channel,
    // never a process on a pseudo-console (kb c-world-native-panes-now, ORD-1050).
    struct lang_tab_new r = {.target = &target, .detached = true, .program = &program, .native = true};
    spawn_tab_options(t, a, &r.options);
    struct lang_tab_new_answer *made = nullptr;
    enum status s = world->tab_new(world->context, &r, &made, err);
    spawn_options_drop(a, &r.options);
    lang_strs_drop(a, &program.argv);
    if (s == status_ok) {
        *tab = made != nullptr && made->tab != nullptr ? made->tab->id : 0;
        lang_free(a, &lang_tab_new_answer_desc, made);
    }
    return s;
}

STATUS enum status spawn_open(const struct spawn_world *world, const struct spawn_tab *t, uint32_t *tab,
                              struct error *err) {
    struct spawn_process p = {.below = spawn_below, .role = spawn_role, .ask_host = spawn_ask_host};
    return spawn_open_with(world, t, &p, tab, err);
}
