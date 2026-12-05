"""Pass a window template bundle and optionally --desktop."""

import sys
from pathlib import Path

import nuxe

blob = Path(sys.argv[1]).read_bytes()
meta, wasm = nuxe.unpack(blob)
host = nuxe.Host(meta, wasm)
host.tick()
assert host.again and host.state[0] == 1
edges = lambda: [c for c in host.commands if c[0] == 1]
before = edges()
assert len(before) == 7
host.mouse = [35, 360, 1]
host.tick()
assert host.state[0] == 1 and edges() == before
host.mouse[2] = 0
for _ in range(45):
    host.tick()
assert host.state[0] == 46 and edges() != before
for invalid in (
    blob[:-1],
    blob + b"x",
    b"X" + blob[1:],
    blob[:44] + bytes([blob[44] ^ 1]) + blob[45:],
):
    try:
        nuxe.unpack(invalid)
    except ValueError:
        pass
    else:
        raise AssertionError("accepted corrupt bundle")

import wasmtime

for wat in (
    '(module (func (export "nux_start") (loop br 0)))',
    '(module (import "foreign" "unknown" (func)) (func (export "nux_start")))',
    '(module (memory 513) (func (export "nux_start")))',
):
    try:
        nuxe.Host(meta, wasmtime.wat2wasm(wat)).tick()
    except (wasmtime.Trap, wasmtime.WasmtimeError):
        pass
    else:
        raise AssertionError("expected host rejection")
if "--desktop" in sys.argv:
    import tkinter

    original = tkinter.Tk

    def create():
        root = original()
        root.withdraw()
        root.after(250, root.destroy)
        return root

    tkinter.Tk = create
    start = host.frame
    host.window()
    assert host.frame > start
print("Window commands, input, integrity and engine limits passed.")
