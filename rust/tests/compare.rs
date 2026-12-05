//! The crate side by side with the Go package (ATT-145). The Go's compare test
//! (compare_test.go) writes its cases and what the Go did with them into `CMP_DIR`; this runs
//! each case through the Rust, prints how many it compared and every difference, and fails on
//! any. Open is replayed against the world's recorded answers, and each request it sends is
//! compared with the Go's. With no `CMP_DIR` it returns at once, so `cargo test` passes.

use std::cell::RefCell;
use std::collections::HashMap;

use at_language as lang;
use base64::Engine;
use prost::Message;
use serde_json::Value;
use spawn::{Process, Tab, World};

fn s(v: &Value) -> String {
    v.as_str().unwrap_or_default().to_string()
}

fn tab(v: &Value) -> Tab {
    Tab {
        session: v["session"]
            .as_u64()
            .map(|id| lang::SessionId { id: id as u32 }),
        dir: s(&v["dir"]),
        name: s(&v["name"]),
        brief: s(&v["brief"]),
        spawned_by: s(&v["spawnedBy"]),
        spawner_name: s(&v["spawnerName"]),
        spawner_mode: s(&v["spawnerMode"]),
        follow_up: s(&v["followUp"]),
        follow_up_from: s(&v["followUpFrom"]),
    }
}

fn bytes(v: &Value) -> Vec<u8> {
    base64::engine::general_purpose::STANDARD
        .decode(s(v))
        .unwrap()
}

/// A world that answers each request with the Go's recorded answer, in order, keeping what
/// differs.
struct Replay<'a> {
    calls: &'a [Value],
    next: RefCell<usize>,
    differ: RefCell<Vec<String>>,
}

impl Replay<'_> {
    fn take<Req: Message + Default + PartialEq + std::fmt::Debug, Ans: Message + Default>(
        &self,
        kind: &str,
        req: Req,
    ) -> Result<Ans, String> {
        let i = *self.next.borrow();
        *self.next.borrow_mut() += 1;
        let Some(call) = self.calls.get(i) else {
            self.differ.borrow_mut().push(format!(
                "Rust sent {kind} {req:?}, the Go sent nothing more"
            ));
            return Err("no recorded answer".into());
        };
        if s(&call["kind"]) != kind {
            self.differ
                .borrow_mut()
                .push(format!("Rust sent {kind}, the Go {}", call["kind"]));
            return Err("another request".into());
        }
        let want = Req::decode(bytes(&call["request"]).as_slice()).unwrap();
        if want != req {
            self.differ
                .borrow_mut()
                .push(format!("{kind}: Rust {req:?}, Go {want:?}"));
        }
        match call.get("error") {
            Some(e) => Err(s(e)),
            None => Ok(Ans::decode(bytes(&call["answer"]).as_slice()).unwrap()),
        }
    }
}

impl World for Replay<'_> {
    fn option_show(&self, r: lang::OptionShow) -> Result<lang::Options, String> {
        self.take("OptionShow", r)
    }
    fn tab_new(&self, r: lang::TabNew) -> Result<lang::TabNewAnswer, String> {
        self.take("TabNew", r)
    }
}

#[test]
fn compare_with_go() {
    let Ok(dir) = std::env::var("CMP_DIR") else {
        return;
    };
    let data = std::fs::read(std::path::Path::new(&dir).join("spawn.json")).unwrap();
    let rec: Value = serde_json::from_slice(&data).unwrap();
    let mut differ = 0;

    let options = rec["options"].as_array().unwrap();
    for c in options {
        let want: HashMap<String, String> = serde_json::from_value(c["options"].clone()).unwrap();
        let got = tab(&c["tab"]).options();
        if got != want {
            differ += 1;
            println!("DIFFERS options {}: Rust {got:?}", c["tab"]);
        }
    }

    // SaveBrief in a root of this run's own, named <ROOT> as the Go's was.
    let root = std::env::temp_dir().join(format!("spawn-compare-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&root);
    std::fs::create_dir_all(&root).unwrap();
    std::fs::write(root.join("a-file"), b"").unwrap();
    let root_s = root.to_string_lossy().to_string();
    let briefs = rec["briefs"].as_array().unwrap();
    for c in briefs {
        let home = s(&c["home"]).replace("<ROOT>", &root_s);
        let now = gotime::Time::unix(c["unix"].as_i64().unwrap(), 0).local();
        let got = match spawn::save_brief(&home, &s(&c["stem"]), &s(&c["prompt"]), &now) {
            Ok(file) => {
                let content = std::fs::read_to_string(&file).unwrap_or_default();
                (file.replace(&root_s, "<ROOT>"), content, String::new())
            }
            Err(e) => (
                String::new(),
                String::new(),
                e.to_string().replace(&root_s, "<ROOT>"),
            ),
        };
        let want = if s(&c["error"]).is_empty() {
            (s(&c["file"]), s(&c["content"]), String::new())
        } else {
            (String::new(), String::new(), s(&c["error"]))
        };
        if got != want {
            differ += 1;
            println!("DIFFERS save_brief {c}: Rust {got:?}");
        }
    }
    let _ = std::fs::remove_dir_all(&root);

    let opens = rec["opens"].as_array().unwrap();
    for c in opens {
        let calls = c["calls"].as_array().cloned().unwrap_or_default();
        let world = Replay {
            calls: &calls,
            next: RefCell::new(0),
            differ: RefCell::new(vec![]),
        };
        let asked = RefCell::new(Vec::<Vec<String>>::new());
        let below = c["below"].as_bool().unwrap();
        let host = s(&c["host"]);
        let host_err = s(&c["hostError"]);
        let got = spawn::open_with(
            &world,
            &tab(&c["tab"]),
            &Process {
                below: &|| below,
                role: &|name, args| {
                    let mut argv = vec![r"C:\ordos\ordos.exe".to_string(), name.to_string()];
                    argv.extend(args.iter().cloned());
                    Ok(argv)
                },
                ask_host: &|args| {
                    asked.borrow_mut().push(args.to_vec());
                    if host_err.is_empty() {
                        Ok(host.clone())
                    } else {
                        Err(host_err.clone())
                    }
                },
            },
        );
        let got = match got {
            Ok(t) => (t.id, String::new()),
            Err(e) => (0, e),
        };
        let want = (c["id"].as_u64().unwrap() as u32, s(&c["error"]));
        let want_asked: Vec<Vec<String>> =
            serde_json::from_value(c["asked"].clone()).unwrap_or_default();
        let mut why = world.differ.into_inner();
        if *world.next.borrow() != calls.len() {
            why.push(format!(
                "Rust sent {} requests, the Go {}",
                world.next.borrow(),
                calls.len()
            ));
        }
        if got != want {
            why.push(format!("answered {got:?}, the Go {want:?}"));
        }
        if asked.into_inner() != want_asked {
            why.push("asked the host otherwise".into());
        }
        if !why.is_empty() {
            differ += 1;
            println!("DIFFERS open {c}: {why:?}");
        }
    }
    println!(
        "spawn: {} options, {} briefs and {} opens compared, {differ} differ",
        options.len(),
        briefs.len(),
        opens.len()
    );
    assert!(!opens.is_empty(), "no cases in {dir}");
    assert_eq!(differ, 0);
}
