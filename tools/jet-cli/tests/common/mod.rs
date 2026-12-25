//! What the tests share: two rules, and folders to run jet-cli in.
use std::io::Write;
use std::path::PathBuf;
use std::process::{Command, Stdio};

pub const FEE: &str = r#"{
  "jet": "0.1",
  "inputs": { "total": "double", "is_member": "bool = false" },
  "steps": { "fee": "if is_member || total >= 500 then 0 else 39", "vat": "total * 0.2" },
  "outputs": ["fee", "vat"]
}"#;
pub const SIGNUP: &str = r#"{
  "jet": "0.1",
  "inputs": { "email": "string" },
  "steps": { "ok": "email.matches('@')" },
  "outputs": ["ok"]
}"#;
pub const MATCHES: &str = "matches=string, string -> bool";

/// A folder of its own for one test.
pub struct Dir(pub PathBuf);

impl Dir {
    pub fn new(name: &str) -> Dir {
        let dir = PathBuf::from(env!("CARGO_TARGET_TMPDIR")).join(name);
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        Dir(dir)
    }

    pub fn file(self, name: &str, text: &str) -> Dir {
        let path = self.0.join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
        self
    }

    /// Runs jet-cli here: whether it succeeded, stdout and stderr.
    pub fn jet(&self, args: &[&str], stdin: &str) -> (bool, String, String) {
        let mut child = Command::new(env!("CARGO_BIN_EXE_jet-cli"))
            .args(args)
            .current_dir(&self.0)
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .spawn()
            .unwrap();
        // A command that doesn't read stdin may already have closed it.
        let _ = child.stdin.take().unwrap().write_all(stdin.as_bytes());
        let out = child.wait_with_output().unwrap();
        (out.status.success(), String::from_utf8(out.stdout).unwrap(), String::from_utf8(out.stderr).unwrap())
    }

    /// Runs jet-cli, which must fail and say `message`.
    pub fn fails(&self, args: &[&str], message: &str) {
        let (ok, out, err) = self.jet(args, "");
        assert!(!ok, "expected a failure:\n{out}{err}");
        assert!(format!("{out}{err}").contains(message), "expected '{message}' in:\n{out}{err}");
    }

    pub fn passes(&self, args: &[&str], message: &str) {
        let (ok, out, err) = self.jet(args, "");
        assert!(ok, "expected success:\n{out}{err}");
        assert!(out.contains(message), "expected '{message}' in:\n{out}");
    }
}
