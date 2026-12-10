"""Integration checks against the staged SDK. No camera or board is accessed."""
import subprocess
import tempfile
from pathlib import Path

sdk = Path("out/preview-26").resolve()
lab = sdk / "examples/device_lab"

def run(*args, status=0):
    p = subprocess.run([sdk / "nux.exe", *args], capture_output=True, text=True, timeout=60)
    assert p.returncode == status, (args, p.stdout, p.stderr)
    return p

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    model = root / "model.nux"
    trained = run("run", lab / "src/main.nux").stdout
    assert trained.strip() == (lab / "classifier.nux").read_text().strip(), trained
    model.write_text(trained, encoding="ascii")
    run("run", lab / "tests/model.nux")
    run("device", "list")
    log = root / "input.txt"
    log.write_bytes(b"boot\r\n100\r\n900\n500\n-2147483648\n2147483647\n" + b"1"*80 + b"\n2147483648\n501")
    stats = run("device", "stats", log, status=1)
    assert stats.stdout.splitlines() == ["samples=6","invalid=3","min=-2147483648","max=2147483647"]
    clean = root / "clean.txt"
    clean.write_bytes(b"-8\r\n-4")
    assert run("device", "stats", clean).stdout.splitlines() == ["samples=2","invalid=0","min=-8","max=-4"]
    clean.write_bytes(b"")
    assert run("device", "stats", clean, status=1).stdout.splitlines() == ["samples=0","invalid=0"]
    result = run("device", model, "--replay", log)
    assert result.stdout.splitlines() == ["100,0","900,1","500,0","-2147483648,-1","2147483647,-1","501,1"], result
    assert "6 samples, 3 invalid lines" in result.stderr
    assert run("device", model, "--replay", log, "--count", "2").stdout.splitlines() == ["100,0","900,1"]
    run("device", model, "--replay", log, "--count", "7", status=1)
    run("device", model, "--port", "invalid", status=1)
    obj = root / "classifier.o"
    run("object", model, obj, "--target", "esp32c3", "--tiny")
    header = obj.read_bytes()
    assert header[:6] == b"\x7fELF\x01\x01" and int.from_bytes(header[18:20], "little") == 243
print("Training, replay, serial argument validation and ESP32-C3 object checks passed")
