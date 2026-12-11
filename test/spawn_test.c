// The Rust's tests.rs (the Go's spawn_test.go), on a world that keeps what it was asked.
#include "spawn.h"

#include <ammon_test.h>
#include <platform.h>

#define B(b) buf_str(&(b))

// What the fake world was asked for, kept: the last TabNew's facts.
struct fake_world {
    const char *app; // nullptr: asked below Medium
    size_t made;
    bool detached;
    bool native;
    struct buf argv; // the argv, each word ending in '|'
    struct buf working_directory;
    size_t options;
    size_t environment;
};

STATUS static enum status fake_option_show(void *context, const struct lang_option_show *r, struct lang_options **answer,
                                    struct error *err) {
    struct fake_world *w = context;
    if (w->app == nullptr) {
        error_set(err, "the world was asked below Medium");
        return status_failed;
    }
    if (!r->global || !r->has_name || !str_eq(r->name, STR(SPAWN_APP_OPTION))) {
        fault("asked for another option");
    }
    struct allocator *a = alloc_heap();
    struct lang_options *o = lang_new(a, &lang_options_desc);
    struct lang_option_value *v = lang_list_push(a, &lang_option_value_desc, &o->options);
    v->name = lang_str_copy(a, STR(SPAWN_APP_OPTION));
    v->value = lang_new(a, &lang_value_desc);
    lang_value_set_text(v->value, lang_str_copy(a, str_from(w->app)));
    *answer = o;
    return status_ok;
}

STATUS static enum status fake_tab_new(void *context, const struct lang_tab_new *r, struct lang_tab_new_answer **answer,
                                struct error *err) {
    struct fake_world *w = context;
    if (w->app == nullptr) {
        error_set(err, "the world was asked below Medium");
        return status_failed;
    }
    w->made++;
    w->detached = r->detached;
    w->native = r->native;
    buf_clear(&w->argv);
    for (size_t i = 0; i < r->program->argv.len; i++) {
        buf_put(&w->argv, r->program->argv.items[i]);
        buf_put_byte(&w->argv, '|');
    }
    buf_clear(&w->working_directory);
    buf_put(&w->working_directory, r->program->working_directory);
    w->options = r->options.len;
    w->environment = r->program->environment.len;
    struct allocator *a = alloc_heap();
    struct lang_tab_new_answer *made = lang_new(a, &lang_tab_new_answer_desc);
    made->tab = lang_new(a, &lang_tab_id_desc);
    made->tab->id = 7;
    made->pane = lang_new(a, &lang_pane_id_desc);
    made->pane->id = 9;
    *answer = made;
    return status_ok;
}

static struct fake_world fake(const char *app) {
    struct fake_world w = {.app = app};
    buf_init(&w.argv, alloc_heap());
    buf_init(&w.working_directory, alloc_heap());
    return w;
}

static void fake_drop(struct fake_world *w) {
    buf_drop(&w->argv);
    buf_drop(&w->working_directory);
}

static struct spawn_tab tab(void) {
    return (struct spawn_tab){
        .session = 3,
        .has_session = true,
        .dir = STR("D:\\repos\\claude-harness"),
        .name = STR("fix-tabs"),
        .brief = STR("C:\\Users\\n\\.claude-spawn\\fix-tabs-1.md"),
        .spawned_by = STR("abc-1"),
        .follow_up = STR("812"),
        .follow_up_from = STR("claude-abc-1"),
    };
}

// The process: below Medium or not, with the host answering host; what it asked the host is
// kept, each word ending in '|'.
struct process {
    bool low;
    const char *host;
    size_t asks;
    struct buf asked;
};

static bool fake_below(void *context) {
    return ((struct process *)context)->low;
}

STATUS static enum status fake_role(void *context, str name, const str *args, size_t count, struct allocator *a,
                             struct lang_strs *argv, struct error *err) {
    (void)context;
    (void)err;
    lang_strs_push(a, argv, STR("C:\\ix\\ix.exe"));
    lang_strs_push(a, argv, name);
    for (size_t i = 0; i < count; i++) {
        lang_strs_push(a, argv, args[i]);
    }
    return status_ok;
}

STATUS static enum status fake_ask_host(void *context, const str *args, size_t count, struct buf *out, struct error *err) {
    (void)err;
    struct process *p = context;
    p->asks++;
    for (size_t i = 0; i < count; i++) {
        buf_put(&p->asked, args[i]);
        buf_put_byte(&p->asked, '|');
    }
    buf_put(out, str_from(p->host));
    return status_ok;
}

// Opens t as though below Medium or not, with the host answering host.
STATUS static enum status open_at(struct fake_world *w, const struct spawn_tab *t, struct process *p, uint32_t *got,
                           struct error *err) {
    struct spawn_world world = {.option_show = fake_option_show, .tab_new = fake_tab_new, .context = w};
    struct spawn_process process = {
        .below = fake_below, .role = fake_role, .ask_host = fake_ask_host, .context = p};
    return spawn_open_with(&world, t, &process, got, err);
}

static struct process process(bool low, const char *host) {
    struct process p = {.low = low, .host = host};
    buf_init(&p.asked, alloc_heap());
    return p;
}

TEST(below_medium_asks_the_host) {
    struct fake_world w = fake(nullptr);
    struct process p = process(true, "@12");
    struct spawn_tab t = tab();
    uint32_t got = 0;
    struct error err;
    CHECK_EQ(open_at(&w, &t, &p, &got, &err), status_ok);
    EXPECT_EQ(got, 12);
    EXPECT_EQ(p.asks, 1);
    EXPECT_STR_EQ(B(p.asked), STR("-session|abc-1|-C|D:\\repos\\claude-harness|-prompt-file|"
                                  "C:\\Users\\n\\.claude-spawn\\fix-tabs-1.md|-name|fix-tabs|-followup|812|"
                                  "-followup-from|claude-abc-1|"));
    buf_drop(&p.asked);
    fake_drop(&w);
}

TEST(below_medium_refusals) {
    struct fake_world w = fake(nullptr);
    struct error err;
    uint32_t got = 0;
    struct spawn_tab orphan = tab();
    orphan.spawned_by = STR("");
    struct process p = process(true, "@12");
    EXPECT_NE(open_at(&w, &orphan, &p, &got, &err), status_ok);
    struct spawn_tab spawner = tab();
    spawner.spawner_name = STR("nelsonlaptop's session");
    EXPECT_NE(open_at(&w, &spawner, &p, &got, &err), status_ok);
    EXPECT_EQ(p.asks, 0);
    buf_drop(&p.asked);
    const char *answers[] = {"no tab here", "12", "@+5", "@4294967296", "@"};
    for (size_t i = 0; i < sizeof answers / sizeof answers[0]; i++) {
        struct process q = process(true, answers[i]);
        struct spawn_tab t = tab();
        if (open_at(&w, &t, &q, &got, &err) == status_ok) {
            fault("took %s", answers[i]);
        }
        buf_drop(&q.asked);
    }
    fake_drop(&w);
}

TEST(a_host_that_prints_no_tab_is_quoted) {
    struct fake_world w = fake(nullptr);
    struct process p = process(true, "no tab\there");
    struct spawn_tab t = tab();
    uint32_t got = 0;
    struct error err;
    CHECK_NE(open_at(&w, &t, &p, &got, &err), status_ok);
    EXPECT_STR_EQ(error_text(&err), STR("claude-harness open-window printed \"no tab\\there\", not a tab"));
    buf_drop(&p.asked);
    fake_drop(&w);
}

TEST(at_medium_asks_the_world) {
    struct fake_world w = fake("claude-harness");
    struct process p = process(false, "@12");
    struct spawn_tab t = tab();
    uint32_t got = 0;
    struct error err;
    CHECK_EQ(open_at(&w, &t, &p, &got, &err), status_ok);
    EXPECT_EQ(got, 7);
    EXPECT_EQ(p.asks, 0);
    CHECK_EQ(w.made, 1);
    EXPECT(w.detached);
    // claude-harness runs in a native pane, not as ix.exe on a pseudo-console (ORD-1050).
    EXPECT(w.native);
    EXPECT_STR_EQ(B(w.argv), STR("C:\\ix\\ix.exe|claude-harness|-prompt-file|"
                                 "C:\\Users\\n\\.claude-spawn\\fix-tabs-1.md|-name|fix-tabs|"));
    EXPECT_STR_EQ(B(w.working_directory), STR("D:\\repos\\claude-harness"));
    EXPECT_EQ(w.options, 4);
    EXPECT_EQ(w.environment, 0);
    buf_drop(&p.asked);
    fake_drop(&w);
}

TEST(needs_claude_harness) {
    struct fake_world w = fake("claude-code");
    struct process p = process(false, "@12");
    struct spawn_tab t = tab();
    uint32_t got = 0;
    struct error err;
    CHECK_NE(open_at(&w, &t, &p, &got, &err), status_ok);
    EXPECT_STR_EQ(error_text(&err),
                  STR("the world's @claude-app is \"claude-code\": a spawned session runs in claude-harness"));
    EXPECT_EQ(w.made, 0);
    buf_drop(&p.asked);
    fake_drop(&w);
}

TEST(a_tab_with_no_session_is_refused) {
    struct fake_world w = fake("claude-harness");
    struct process p = process(false, "@12");
    struct spawn_tab t = tab();
    t.has_session = false;
    uint32_t got = 0;
    struct error err;
    CHECK_NE(open_at(&w, &t, &p, &got, &err), status_ok);
    EXPECT_STR_EQ(error_text(&err), STR("no session to open the tab in"));
    buf_drop(&p.asked);
    fake_drop(&w);
}

TEST(the_options_are_the_facts_given_and_the_brief) {
    struct allocator *a = alloc_heap();
    struct spawn_tab t = tab();
    struct lang_pairs o = {0};
    spawn_tab_options(&t, a, &o);
    EXPECT_EQ(o.len, 4);
    str v;
    CHECK(lang_pairs_get(&o, STR(SPAWN_OPTION_SPAWN_BRIEF), &v));
    EXPECT_STR_EQ(v, t.brief);
    CHECK(lang_pairs_get(&o, STR(SPAWN_OPTION_FOLLOW_UP), &v));
    EXPECT_STR_EQ(v, STR("812"));
    EXPECT(!lang_pairs_get(&o, STR(SPAWN_OPTION_SPAWNER_NAME), &v));
    spawn_options_drop(a, &o);
    struct spawn_tab bare = {.brief = STR("b.md")};
    spawn_tab_options(&bare, a, &o);
    EXPECT_EQ(o.len, 1);
    spawn_options_drop(a, &o);
}

TEST(a_brief_is_saved_under_claude_spawn) {
    struct allocator *a = alloc_heap();
    struct buf home;
    struct buf tmp;
    struct buf name;
    struct buf file;
    struct buf text;
    buf_init(&home, a);
    buf_init(&tmp, a);
    buf_init(&name, a);
    buf_init(&file, a);
    buf_init(&text, a);
    platform_temp_dir(&tmp);
    buf_format(&name, "spawn-test-%u", (unsigned)platform_process_id());
    platform_path_join(&home, B(tmp), B(name));
    struct error err;
    // 2026-12-08 21:07:05 UTC, written at UTC-8.
    CHECK_EQ(spawn_save_brief(B(home), STR("fix-tabs"), STR("Fix the tabs."), 1796764025, -8 * 3600, &file, &err),
             status_ok);
    EXPECT_CONTAINS(B(file), ".claude-spawn");
    EXPECT_CONTAINS(B(file), "fix-tabs-20261208-130705.md");
    CHECK_EQ(platform_file_read(B(file), &text, &err), status_ok);
    EXPECT_STR_EQ(B(text), STR("Fix the tabs.\n"));
    CHECK_EQ(platform_file_remove(B(file), &err), status_ok);
    struct buf dir;
    buf_init(&dir, a);
    platform_path_join(&dir, B(home), STR(".claude-spawn"));
    CHECK_EQ(platform_dir_remove(B(dir), &err), status_ok);
    CHECK_EQ(platform_dir_remove(B(home), &err), status_ok);
    buf_drop(&dir);
    buf_drop(&text);
    buf_drop(&file);
    buf_drop(&name);
    buf_drop(&tmp);
    buf_drop(&home);
}

TEST(a_stamp_before_1970_and_past_midnight_is_gos) {
    struct allocator *a = alloc_heap();
    struct buf home;
    struct buf tmp;
    struct buf file;
    buf_init(&home, a);
    buf_init(&tmp, a);
    buf_init(&file, a);
    platform_temp_dir(&tmp);
    struct buf name;
    buf_init(&name, a);
    buf_format(&name, "spawn-test-old-%u", (unsigned)platform_process_id());
    platform_path_join(&home, B(tmp), B(name));
    struct error err;
    // 1969-12-31 23:59:59 UTC, and the same moment at UTC+1: 1970-01-01 00:59:59.
    CHECK_EQ(spawn_save_brief(B(home), STR("a"), STR(""), -1, 0, &file, &err), status_ok);
    EXPECT_CONTAINS(B(file), "a-19691231-235959.md");
    CHECK_EQ(platform_file_remove(B(file), &err), status_ok);
    buf_clear(&file);
    CHECK_EQ(spawn_save_brief(B(home), STR("a"), STR(""), -1, 3600, &file, &err), status_ok);
    EXPECT_CONTAINS(B(file), "a-19700101-005959.md");
    CHECK_EQ(platform_file_remove(B(file), &err), status_ok);
    struct buf dir;
    buf_init(&dir, a);
    platform_path_join(&dir, B(home), STR(".claude-spawn"));
    CHECK_EQ(platform_dir_remove(B(dir), &err), status_ok);
    CHECK_EQ(platform_dir_remove(B(home), &err), status_ok);
    buf_drop(&dir);
    buf_drop(&name);
    buf_drop(&file);
    buf_drop(&tmp);
    buf_drop(&home);
}

TEST(parse_u32_is_gos) {
    uint32_t v = 0;
    EXPECT(spawn_parse_u32(STR("4294967295"), &v));
    EXPECT_EQ(v, 4294967295u);
    EXPECT(!spawn_parse_u32(STR("4294967296"), &v));
    EXPECT(!spawn_parse_u32(STR("+5"), &v));
    EXPECT(!spawn_parse_u32(STR(""), &v));
    EXPECT(spawn_parse_u32(STR("007"), &v));
    EXPECT_EQ(v, 7);
}

TEST(the_c_port_has_no_host_to_ask) {
    struct buf out;
    buf_init(&out, alloc_heap());
    struct error err;
    str args[] = {STR("-session"), STR("s")};
    CHECK_NE(spawn_ask_host(nullptr, args, 2, &out, &err), status_ok);
    EXPECT_CONTAINS(error_text(&err), "ORD-166");
    buf_drop(&out);
}

// The tab's words are this build's ix.exe with the role first; a test program is in no world's
// folder, so spawn_role says it can't start the role and adds no words.
TEST(a_role_outside_a_world_s_folder_cant_start) {
    struct lang_strs argv = {};
    struct error err;
    str args[] = {STR("open")};
    CHECK_NE(spawn_role(nullptr, STR("claude-harness"), args, 1, alloc_heap(), &argv, &err), status_ok);
    EXPECT_CONTAINS(error_text(&err), "starting claude-harness: ");
    EXPECT_EQ(argv.len, 0U);
    lang_strs_drop(alloc_heap(), &argv);
}
