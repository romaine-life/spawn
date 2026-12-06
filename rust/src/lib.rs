//! Starts a Claude session from a brief in a new background tab of the world: the Go package
//! `forgejo.romaine.life/ordos/spawn` in Rust (ATT-145), what /new-window and a follow-up's
//! session both do (strip spawn, claude-pane open, AGT-65). The tab runs at-claude, which
//! every Claude tab is (HOMECFG-246), with the brief as its first prompt, read from a file
//! saved under ~/.claude-spawn and never typed. Below Medium integrity, as a Low claude's
//! tools run, the world refuses a new tab, so the session's at-claude host opens it instead
//! (at-claude open-window).

use std::collections::HashMap;
use std::process::{Command, Stdio};

use at_language as lang;

/// Tab is one session to start.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Tab {
    /// The session the tab opens in.
    pub session: Option<lang::SessionId>,
    /// The folder the session starts in.
    pub dir: String,
    /// The session's name from its first moment (ATC-190); "" lets at-claude name it.
    pub name: String,
    /// The saved prompt file, from [`save_brief`].
    pub brief: String,
    /// The session that started it, kept as its origin (HOMECFG-181).
    pub spawned_by: String,
    /// The spawning session's name, for a tab opened for another PC's session.
    pub spawner_name: String,
    /// The spawning session's permission mode, for a tab opened for another PC's session.
    pub spawner_mode: String,
    /// A follow-up's work package (strip spawn): with `follow_up_from`, the only facts a tab
    /// opened for a session below Medium takes.
    pub follow_up: String,
    /// The session that filed the follow-up.
    pub follow_up_from: String,
}

// The new tab's facts, set as its options by the TabNew that opens it, before its program
// starts, and read by the session in it from its own pane, which the world answers
// (language-and-tools 3: tools read no environment).
pub const OPTION_SPAWN_BRIEF: &str = "@at-spawn-brief";
pub const OPTION_SPAWNED_BY: &str = "@at-spawned-by";
pub const OPTION_SPAWNER_NAME: &str = "@at-spawner-name";
pub const OPTION_SPAWNER_MODE: &str = "@at-spawner-mode";
pub const OPTION_FOLLOW_UP: &str = "@at-followup";
pub const OPTION_FOLLOW_UP_FROM: &str = "@at-followup-from";

impl Tab {
    /// The tab's facts as the options its TabNew sets: each one given, and the brief always.
    pub fn options(&self) -> HashMap<String, String> {
        let mut options = HashMap::from([(OPTION_SPAWN_BRIEF.to_string(), self.brief.clone())]);
        for (name, value) in [
            (OPTION_SPAWNED_BY, &self.spawned_by),
            (OPTION_SPAWNER_NAME, &self.spawner_name),
            (OPTION_SPAWNER_MODE, &self.spawner_mode),
            (OPTION_FOLLOW_UP, &self.follow_up),
            (OPTION_FOLLOW_UP_FROM, &self.follow_up_from),
        ] {
            if !value.is_empty() {
                options.insert(name.to_string(), value.clone());
            }
        }
        options
    }
}

/// Writes the prompt to ~/.claude-spawn/<stem>-<stamp>.md, where a spawned session's
/// starting prompt is kept (claude-transcripts recognises a launch by it), and returns the
/// file. `now` is the moment the stamp is written from, in its own zone (Go's `time.Now()`
/// is `gotime::Time::now().local()`).
pub fn save_brief(
    home: &str,
    stem: &str,
    prompt: &str,
    now: &gotime::Time,
) -> std::io::Result<String> {
    let dir = gopath::join(&[home, ".claude-spawn"]);
    goos::mkdir_all(&dir, 0o700)?;
    let file = gopath::join(&[
        &dir,
        &format!("{stem}-{}.md", now.format("20060102-150405")),
    ]);
    goos::write_file(&file, format!("{prompt}\n").as_bytes(), 0o600)?;
    Ok(file)
}

/// What [`open`] asks of a world: a connection from the language's client, or a caller's own
/// (one that bounds each request in time, or a test's). An error is its text.
pub trait World {
    fn option_show(&self, r: lang::OptionShow) -> Result<lang::Options, String>;
    fn tab_new(&self, r: lang::TabNew) -> Result<lang::TabNewAnswer, String>;
}

impl World for lang::World {
    fn option_show(&self, r: lang::OptionShow) -> Result<lang::Options, String> {
        lang::World::option_show(self, r).map_err(|e| e.to_string())
    }
    fn tab_new(&self, r: lang::TabNew) -> Result<lang::TabNewAnswer, String> {
        lang::World::tab_new(self, r).map_err(|e| e.to_string())
    }
}

/// The option naming the app every Claude tab runs.
const APP_OPTION: &str = "@claude-app";

/// Builds the argv that starts a role of the world, from the role and its arguments.
pub type Role<'a> = dyn Fn(&str, &[String]) -> Result<Vec<String>, String> + 'a;

/// What [`open_with`] takes from the process it runs in; a test gives its own.
pub struct Process<'a> {
    /// Whether this process runs below Medium integrity, as a Low claude's tools do.
    pub below: &'a dyn Fn() -> bool,
    /// The argv that starts a role of the world: this build's ordos.exe with the role first,
    /// never a name looked up on PATH nor the hard link this process was started by
    /// (ordos.md 2.1, at-language's role).
    pub role: &'a Role<'a>,
    /// Runs `at-claude open-window` with these arguments and returns what it printed.
    pub ask_host: &'a dyn Fn(&[String]) -> Result<String, String>,
}

/// Opens the tab, in the background, and returns it. Below Medium integrity it asks the
/// session's host to, and the world isn't asked.
pub fn open(world: &dyn World, tab: &Tab) -> Result<lang::TabId, String> {
    open_with(
        world,
        tab,
        &Process {
            below: &below,
            role: &role,
            ask_host: &ask_host,
        },
    )
}

/// [`open`] with the process's facts given.
pub fn open_with(world: &dyn World, w: &Tab, p: &Process) -> Result<lang::TabId, String> {
    if (p.below)() {
        return through_host(w, p);
    }
    let Some(session) = &w.session else {
        return Err("no session to open the tab in".into());
    };
    let options = world.option_show(lang::OptionShow {
        global: true,
        name: Some(APP_OPTION.into()),
        quiet: true,
        ..Default::default()
    })?;
    let app = options
        .options
        .iter()
        .find(|o| o.name == APP_OPTION)
        .map(|o| text(o.value.as_ref()))
        .unwrap_or_default();
    if app != "at-claude" {
        return Err(format!(
            "the world's {APP_OPTION} is {}: a spawned session runs in at-claude",
            gostrings::strconv::quote(&app)
        ));
    }
    let mut args = vec!["-prompt-file".to_string(), w.brief.clone()];
    if !w.name.is_empty() {
        args.extend(["-name".to_string(), w.name.clone()]);
    }
    let argv = (p.role)("at-claude", &args)?;
    let made = world.tab_new(lang::TabNew {
        target: Some(lang::Target {
            target: Some(lang::target::Target::Session(lang::SessionId {
                id: session.id,
            })),
        }),
        detached: true,
        options: w.options(),
        program: Some(lang::Program {
            argv,
            working_directory: w.dir.clone(),
            ..Default::default()
        }),
        ..Default::default()
    })?;
    Ok(made.tab.unwrap_or_default())
}

/// A text value as the Go's `GetText` reads it: "" for any other kind or none.
fn text(v: Option<&lang::Value>) -> String {
    match v.and_then(|v| v.value.as_ref()) {
        Some(lang::value::Value::Text(t)) => t.clone(),
        _ => String::new(),
    }
}

/// Whether this process runs below Medium integrity, as a Low claude's tools do.
pub fn below() -> bool {
    strip_protocol::own_level() < strip_protocol::LEVEL_MEDIUM
}

/// The argv that starts `name` with `args` in this build (at-language's role, Go's
/// self.Role).
pub fn role(name: &str, args: &[String]) -> Result<Vec<String>, String> {
    let file = lang::role::file().map_err(|e| format!("starting {name}: {e}"))?;
    let mut argv = vec![file.to_string_lossy().into_owned(), name.to_string()];
    argv.extend(args.iter().cloned());
    Ok(argv)
}

/// Runs `at-claude open-window` with args and returns what it printed, trimmed.
pub fn ask_host(args: &[String]) -> Result<String, String> {
    let mut all = vec!["open-window".to_string()];
    all.extend(args.iter().cloned());
    let argv = role("at-claude", &all)?;
    let mut cmd = Command::new(&argv[0]);
    cmd.args(&argv[1..]).stdin(Stdio::null());
    hide_console(&mut cmd);
    let out = cmd
        .output()
        .map_err(|e| format!("at-claude open-window: {e} "))?;
    if !out.status.success() {
        return Err(format!(
            "at-claude open-window: {} {}",
            exit_status(&out.status),
            gostrings::strings::trim_space(&String::from_utf8_lossy(&out.stderr))
        ));
    }
    Ok(gostrings::strings::trim_space(&String::from_utf8_lossy(&out.stdout)).to_string())
}

/// An exit as Go's `*exec.ExitError` words it.
fn exit_status(s: &std::process::ExitStatus) -> String {
    match s.code() {
        Some(code) => format!("exit status {code}"),
        None => format!("{s}"),
    }
}

/// Gives a console program a console no one sees.
#[cfg(windows)]
fn hide_console(cmd: &mut Command) {
    use std::os::windows::process::CommandExt;
    const CREATE_NO_WINDOW: u32 = 0x0800_0000;
    cmd.creation_flags(CREATE_NO_WINDOW);
}

/// Does nothing here: only Windows gives a child program a console.
#[cfg(not(windows))]
fn hide_console(_: &mut Command) {}

/// Has the at-claude host of the session that spawns the tab open it: the host checks the
/// request and runs claude-pane at its own level, which opens it through the world as Open
/// does there, in the host's own session, which is the spawner's, so Session isn't sent. The
/// spawner is the session the host is found by, and a follow-up's facts are the only ones it
/// passes on.
fn through_host(w: &Tab, p: &Process) -> Result<lang::TabId, String> {
    if w.spawned_by.is_empty() {
        return Err("below Medium integrity the spawning session's at-claude opens the tab, and no spawning session is named to find it by".into());
    }
    if !w.spawner_name.is_empty() || !w.spawner_mode.is_empty() {
        return Err("below Medium integrity a new tab takes only a follow-up's facts, not a spawner's name or mode".into());
    }
    let mut args: Vec<String> = [
        "-session",
        &w.spawned_by,
        "-C",
        &w.dir,
        "-prompt-file",
        &w.brief,
    ]
    .iter()
    .map(|s| s.to_string())
    .collect();
    for (flag, value) in [
        ("-name", &w.name),
        ("-followup", &w.follow_up),
        ("-followup-from", &w.follow_up_from),
    ] {
        if !value.is_empty() {
            args.extend([flag.to_string(), value.clone()]);
        }
    }
    let tab = (p.ask_host)(&args)?;
    match tab.strip_prefix('@').and_then(parse_u32) {
        Some(id) => Ok(lang::TabId { id }),
        None => Err(format!(
            "at-claude open-window printed {}, not a tab",
            gostrings::strconv::quote(&tab)
        )),
    }
}

/// A decimal uint32 as Go's `strconv.ParseUint(s, 10, 32)` takes one: digits only, no sign.
pub fn parse_u32(s: &str) -> Option<u32> {
    if s.is_empty() || !s.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    s.parse().ok()
}

#[cfg(test)]
mod tests;
