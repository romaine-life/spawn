//! The Go's spawn_test.go, on a world that keeps what it was asked.

use std::cell::RefCell;

use super::*;

struct FakeWorld {
    app: Option<String>,
    made: RefCell<Vec<lang::TabNew>>,
}

impl World for FakeWorld {
    fn option_show(&self, r: lang::OptionShow) -> Result<lang::Options, String> {
        let app = self.app.clone().ok_or("the world was asked below Medium")?;
        assert!(
            r.global && r.name.as_deref() == Some(APP_OPTION),
            "asked for {r:?}"
        );
        Ok(lang::Options {
            options: vec![lang::OptionValue {
                name: APP_OPTION.into(),
                value: Some(lang::Value {
                    value: Some(lang::value::Value::Text(app)),
                }),
                inherited: false,
            }],
        })
    }
    fn tab_new(&self, r: lang::TabNew) -> Result<lang::TabNewAnswer, String> {
        self.app
            .as_ref()
            .ok_or("the world was asked below Medium")?;
        self.made.borrow_mut().push(r);
        Ok(lang::TabNewAnswer {
            tab: Some(lang::TabId { id: 7 }),
            pane: Some(lang::PaneId { id: 9 }),
            ..Default::default()
        })
    }
}

fn world(app: Option<&str>) -> FakeWorld {
    FakeWorld {
        app: app.map(str::to_string),
        made: RefCell::new(vec![]),
    }
}

fn tab() -> Tab {
    Tab {
        session: Some(lang::SessionId { id: 3 }),
        dir: r"D:\repos\at-claude".into(),
        name: "fix-tabs".into(),
        brief: r"C:\Users\n\.claude-spawn\fix-tabs-1.md".into(),
        spawned_by: "abc-1".into(),
        follow_up: "812".into(),
        follow_up_from: "claude-abc-1".into(),
        ..Default::default()
    }
}

/// Opens `w` as though below Medium or not, with the host answering `host`; returns what it
/// asked the host.
fn open_at(
    world: &FakeWorld,
    w: &Tab,
    low: bool,
    host: &str,
) -> (Result<lang::TabId, String>, Vec<Vec<String>>) {
    let asked = RefCell::new(vec![]);
    let got = open_with(
        world,
        w,
        &Process {
            below: &|| low,
            role: &|name, args| {
                let mut argv = vec![r"C:\ordos\ordos.exe".to_string(), name.to_string()];
                argv.extend(args.iter().cloned());
                Ok(argv)
            },
            ask_host: &|args| {
                asked.borrow_mut().push(args.to_vec());
                Ok(host.to_string())
            },
        },
    );
    (got, asked.into_inner())
}

#[test]
fn below_medium_asks_the_host() {
    let (got, asked) = open_at(&world(None), &tab(), true, "@12");
    assert_eq!(got, Ok(lang::TabId { id: 12 }));
    let want: Vec<String> = [
        "-session",
        "abc-1",
        "-C",
        r"D:\repos\at-claude",
        "-prompt-file",
        r"C:\Users\n\.claude-spawn\fix-tabs-1.md",
        "-name",
        "fix-tabs",
        "-followup",
        "812",
        "-followup-from",
        "claude-abc-1",
    ]
    .map(String::from)
    .to_vec();
    assert_eq!(asked, vec![want]);
}

#[test]
fn below_medium_refusals() {
    let orphan = Tab {
        spawned_by: String::new(),
        ..tab()
    };
    let (got, asked) = open_at(&world(None), &orphan, true, "@12");
    assert!(got.is_err() && asked.is_empty());
    let spawner = Tab {
        spawner_name: "nelsonlaptop's session".into(),
        ..tab()
    };
    let (got, asked) = open_at(&world(None), &spawner, true, "@12");
    assert!(got.is_err() && asked.is_empty());
    for answer in ["no tab here", "12", "@+5", "@4294967296", "@"] {
        let (got, _) = open_at(&world(None), &tab(), true, answer);
        assert!(got.is_err(), "took {answer:?}");
    }
}

#[test]
fn at_medium_asks_the_world() {
    let w = world(Some("at-claude"));
    let (got, asked) = open_at(&w, &tab(), false, "@12");
    assert_eq!(got, Ok(lang::TabId { id: 7 }));
    assert!(asked.is_empty());
    let made = w.made.borrow()[0].clone();
    assert!(made.detached);
    let p = made.program.unwrap();
    assert_eq!(
        p.argv,
        [
            r"C:\ordos\ordos.exe",
            "at-claude",
            "-prompt-file",
            r"C:\Users\n\.claude-spawn\fix-tabs-1.md",
            "-name",
            "fix-tabs"
        ]
        .map(String::from)
    );
    assert_eq!(p.working_directory, r"D:\repos\at-claude");
    assert_eq!(made.options.len(), 4);
    assert!(p.environment.is_empty());
}

#[test]
fn needs_at_claude() {
    let w = world(Some("claude-code"));
    let (got, _) = open_at(&w, &tab(), false, "@12");
    assert_eq!(
        got,
        Err(
            r#"the world's @claude-app is "claude-code": a spawned session runs in at-claude"#
                .to_string()
        )
    );
    assert!(w.made.borrow().is_empty());
}
