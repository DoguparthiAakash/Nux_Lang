use std::{fs, process::Command};

#[test]
fn owned_programs() {
    let dir = std::env::temp_dir().join(format!("nux-owned-{}", std::process::id()));
    fs::create_dir(&dir).unwrap();
    let src = dir.join("test.nux");
    let binary = dir.join("program.exe");
    let compile = |program: &str| {
        fs::write(&src, program).unwrap();
        Command::new(env!("CARGO_BIN_EXE_nux"))
            .arg("build-owned")
            .arg(&src)
            .arg(&binary)
            .output()
            .unwrap()
    };
    for (program, error) in [
        (r#"func main(){var a="x"; var b=a; println(a);}"#, "E0382"),
        (
            r#"func main(){var a="x"; var b=&a; var c=&mut a; println(b);}"#,
            "E0502",
        ),
        (
            r#"func main(){var a="x"; var b=&mut a; var c=&mut a; println(b);}"#,
            "E0499",
        ),
        (
            r#"func bad(x: &string) -> &string {var y="x"; return &y;} func main(){}"#,
            "E0515",
        ),
        ("func main(){ free(1); }", "unsupported"),
        (
            "func main(){ println(9223372036854775808); }",
            "out of range",
        ),
    ] {
        let result = compile(program);
        let stderr = String::from_utf8_lossy(&result.stderr);
        assert!(
            !result.status.success() && stderr.contains(error),
            "{stderr}"
        );
        assert!(!binary.exists());
    }
    let result = compile(include_str!("../examples/owned.nux"));
    assert!(
        result.status.success(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    let result = Command::new(&binary).output().unwrap();
    assert!(result.status.success());
    assert_eq!(result.stdout, b"Nux!\n");
    fs::remove_dir_all(dir).unwrap();
}
