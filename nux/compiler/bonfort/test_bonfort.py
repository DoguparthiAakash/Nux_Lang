"""Integration tests in isolated disposable projects. Run with engine Python."""

import subprocess
import sys
import tempfile
from pathlib import Path

from bonfort import HOME, SDK


def cli(cwd, *args, error=None):
    r = subprocess.run(
        (
            [SDK / "out/preview-21/bonfort.exe", *args]
            if "--native" in sys.argv
            else [sys.executable, HOME / "bonfort.py", *args]
        ),
        cwd=cwd,
        capture_output=True,
        text=True,
    )
    if error:
        assert r.returncode and error in r.stderr, r.stderr
    elif r.returncode:
        raise RuntimeError(r.stderr)
    return r.stdout.strip()


with tempfile.TemporaryDirectory(dir=SDK / "out", prefix="projects ") as folder:
    root = Path(folder)
    app, lib = root / "demo", root / "answer"
    cli(root, "new", "demo")
    cli(root, "new", "answer", "--lib")
    cli(lib, "add", "math")
    cli(lib, "build")
    (lib / "tests").mkdir(exist_ok=True)
    (lib / "tests/basic.nux").write_text(
        "use answer; func main(){assert(answer_answer()==42);}"
    )
    cli(lib, "test")
    cli(app, "add", "answer", "--path", "../answer")
    assert "math" in cli(app, "tree")
    src = app / "src/main.nux"
    src.write_text("use answer; func main(){println(answer_answer());}")
    assert cli(app, "run") == "42"
    (lib / "src/lib.nux").write_text("func answer_answer(){return 43;}")
    cli(app, "build", error="stale")
    cli(app, "lock")
    assert cli(app, "run") == "43"
    cli(app, "remove", "answer")
    cli(app, "build", error="undeclared")
    cli(app, "add", "nuxe")
    for mod in ("geometry", "spatial", "palette", "animation", "algorithms", "random"):
        cli(app, "add", mod)
    src.write_text("""
use geometry; use spatial; use palette; use animation; use algorithms; use random;
func main(){
    var values=[8,1,4,4]; sort(values);
    assert(values[0]==1 && values[3]==8);
    assert(lower_bound(values,4)==as_usize(1));
    assert(random_next(1)==270369);
    assert(v2_length(Vec2(3.0,4.0))==5.0);
    assert(disks_touch(Vec2(0.0,0.0),1.0,Vec2(2.0,0.0),1.0));
    assert(project(Vec3(1.0,0.0,3.0),0,0,10.0).x==3);
    assert(rgb(1,2,3)==0x010203);
    assert(smoothstep(0.5)==0.5);
    println("ok");
}
""")
    assert cli(app, "run", "--tiny") == "ok"
    binary = app / "target/demo.nuxe"
    first = binary.read_bytes()
    cli(app, "build", "--tiny")
    assert binary.read_bytes() == first
    src.write_text((SDK / "ownership.nux").read_text())
    assert cli(app, "run") == "Nux!"
    cli(root, "new", "orbit", "--window")
    win = root / "orbit"
    cli(win, "run", "--headless")
    subprocess.run(
        [sys.executable, HOME / "test_engine.py", win / "target/orbit.nuxe"], check=True
    )
print("Bonfort integration tests passed.")
