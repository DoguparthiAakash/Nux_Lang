"""Independent ZIP and project tests. Python only acts as a test reader."""

import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

sdk = Path(__file__).resolve().parent / "out/preview-21"
with tempfile.TemporaryDirectory(prefix="nux builder ") as tmp:
    root = Path(tmp)
    env = dict(os.environ, PATH=os.environ["SystemRoot"] + r"\System32")

    def call(*args, ok=True):
        p = subprocess.run(
            [sdk / "nux.exe", *args], cwd=root, env=env, capture_output=True
        )
        assert (p.returncode == 0) == ok, (args, p.stdout, p.stderr)

    data = {
        "empty": b"",
        "nested/hello.txt": b"123456789",
        "nested/\u03bb.bin": bytes(range(256)) * 17,
    }
    src = root / "assets"
    (src / "nested").mkdir(parents=True)
    for name, content in data.items():
        (src / name).write_bytes(content)
    call("pack", src, "one.zip")
    first = (root / "one.zip").read_bytes()
    with zipfile.ZipFile(root / "one.zip") as z:
        assert z.namelist() == sorted(data)
        assert all(z.read(k) == v for k, v in data.items())
        assert z.getinfo("nested/hello.txt").CRC == 0xCBF43926
    call("pack", src, "one.zip", ok=False)
    assert first == (root / "one.zip").read_bytes()
    call("pack", src, src / "inside.zip", ok=False)
    call("builder", sdk / "native/catalog.nux", src, "paths.txt")
    assert (root / "paths.txt").read_text(encoding="utf8").splitlines() == sorted(data)
    for action in ["return 1;", "assert(false); return 0;", "emit_file(); return 0;"]:
        script = root / "bad.nux"
        script.write_text(
            "use builder; export func build()->i32 { emit8(3); " + action + " }"
        )
        call("builder", script, src, "bad", ok=False)
        assert not (root / "bad").exists() and not list(root.glob("nux-builder-*"))
    call("new", "custom", "--builder")
    root = root / "custom"
    call("check")
    call("build")
    assert (root / "target/custom.dll").exists()
    call("test")
    call("builder", src, "two.zip")
    assert first == (root / "two.zip").read_bytes()
    lock = root / "Bonfort.lock"
    lock.write_text(lock.read_text().replace("1.0.0", "2.0.0"))
    call("builder", src, "stale.zip", ok=False)
    assert not (root / "stale.zip").exists()
print("Nux archive, custom builder, lock and failure tests passed.")
