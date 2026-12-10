"""Project and language regression tests. Run with the local engine Python."""

import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from bonfort import HOME, SDK

with tempfile.TemporaryDirectory(dir=SDK / "out") as temp:
    root = Path(temp)

    def cli(*args, ok=True, env=None):
        p = subprocess.run(
            (
                [SDK / "out/preview-26/bonfort.exe", *args]
                if "--native" in sys.argv
                else [sys.executable, HOME / "bonfort.py", *args]
            ),
            cwd=root,
            capture_output=True,
            text=True,
            env=env,
        )
        assert (p.returncode == 0) == ok, (args, p.stdout, p.stderr)
        return p.stdout + p.stderr

    cli("new", "demo", "--nuxe")
    root = root / "demo"
    src = root / "src/main.nux"
    original = b"func main(){\nlet x=42\nprintln(x)\n}\n"
    src.write_bytes(original)
    cli("check", ok=False)
    cli("fmt", "--check", ok=False)
    assert "x=42;" in cli("fix")
    assert src.read_bytes() == original
    cli("fix", "--apply")
    cli("fmt", "--check")
    cli("check")
    assert "func main" in cli("inspect")
    assert not (root / "target").exists()
    assert cli("run").strip() == "42"
    assert json.loads(cli("inspect", "target/demo.nuxe"))["metadata"]["name"] == "demo"
    assert all(r["ok"] for r in json.loads(cli("doctor", "--json")))
    cli("doctor", ok=False, env=dict(os.environ, NUX_LLVM_BIN=str(root / "missing")))
    (root / "tests/bad.nux").write_text("func main(){assert(false);}")
    assert "bad.nux" in cli("test", "--list")
    assert "1 passed, 1 failed" in cli("test", ok=False)
    cli("test", "--filter", "smoke")
    cli("test", "--filter", "absent", ok=False)
    src.write_bytes((SDK / "flow.nux").read_bytes())
    assert cli("run", "--tiny").strip() == "5"
    for code in (
        "func main(){let x=1;x=2;}",
        "func f(x:bool)->int{if(x){return 1;}} func main(){}",
        "func f(){break;} func main(){while(true){f();}}",
        "func main(){continue;}",
        "func f(x:bool){if(x){return 1;} return false;} func main(){}",
    ):
        src.write_text(code)
        cli("check", ok=False)
        cli("fix", "--apply", ok=False)
        assert src.read_text() == code
    # More iterations than the host allocation limit, testing release on each exit.
    src.write_text("""
func early() -> int {
    var a=clone("x");
    for i in 0..2 {
        var b=clone("y");
        if(i==0){continue;}
        return 7;
    }
    return 0;
}
func main(){
    for i in 0..5000 {
        assert(early()==7);
        while(true){var c=clone("z"); break;}
    }
}""")
    cli("run")
print("Workflow and control-flow tests passed.")
