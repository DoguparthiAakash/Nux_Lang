"""Nuxe v1 portable bundle and desktop host. No compiler required to run."""

import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

MAGIC = b"NUXE\x01\r\n\x1a"
LIMIT = 16 * 1024 * 1024
MEMORY = 32 * 1024 * 1024


def metadata(meta):
    if not isinstance(meta, dict) or set(meta) != {
        "name",
        "version",
        "mode",
        "width",
        "height",
    }:
        raise ValueError("invalid Nuxe metadata")
    if not re.fullmatch(r"[a-z][a-z0-9_]{0,63}", meta["name"]) or not re.fullmatch(
        r"[0-9]+\.[0-9]+\.[0-9]+", meta["version"]
    ):
        raise ValueError("invalid name or version")
    if meta["mode"] not in ("console", "window") or any(
        type(meta[k]) is not int or not 1 <= meta[k] <= 2048
        for k in ("width", "height")
    ):
        raise ValueError("invalid display settings")
    return meta


def pack(meta, wasm):
    header = json.dumps(metadata(meta), sort_keys=True, separators=(",", ":")).encode()
    body = struct.pack("<I", len(header)) + header + wasm
    blob = MAGIC + hashlib.sha256(body).digest() + body
    unpack(blob)
    return blob


def unpack(blob):
    if not 52 <= len(blob) <= LIMIT or blob[:8] != MAGIC:
        raise ValueError("unsupported or truncated Nuxe bundle")
    if hashlib.sha256(blob[40:]).digest() != blob[8:40]:
        raise ValueError("Nuxe checksum mismatch")
    (size,) = struct.unpack_from("<I", blob, 40)
    if size > 4096 or 44 + size + 8 > len(blob):
        raise ValueError("invalid manifest size")
    wasm = blob[44 + size :]
    if not wasm.startswith(b"\0asm\x01\0\0\0"):
        raise ValueError("expected WebAssembly module")
    return metadata(json.loads(blob[44 : 44 + size])), wasm


class Exit(Exception):
    pass


class Host:
    def __init__(self, meta, wasm):
        import wasmtime as wt

        self.wt = wt
        config = wt.Config()
        config.consume_fuel = True
        self.engine = wt.Engine(config)
        self.module = wt.Module(self.engine, wasm)
        self.meta = meta
        self.frame = 0
        self.mouse = [0, 0, 0]
        self.keys = set()
        self.state = [0] * 256

    def draw(self, op, a, b, c, d, color):
        if self.meta["mode"] != "window":
            raise ValueError("window API used by console application")
        if op in (0, 1, 2, 3, 4):
            if len(self.commands) >= 10000 or not 0 <= color <= 0xFFFFFF:
                raise ValueError("invalid color or drawing limit exceeded")
            self.commands.append((op, a, b, c, d, color))
        elif op == 5:
            return self.meta["width"]
        elif op == 6:
            return self.meta["height"]
        elif op == 7:
            return self.frame
        elif 8 <= op <= 10:
            return self.mouse[op - 8]
        elif op == 11:
            return int(a in self.keys)
        elif op == 12:
            self.again = True
        elif op in (13, 14) and 0 <= a < len(self.state):
            if op == 14:
                self.state[a] = b
            return self.state[a]
        else:
            raise ValueError("unknown drawing operation or invalid state index")
        return 0

    def tick(self):
        wt = self.wt
        self.commands = []
        self.again = False
        # Fresh linear memory per frame. Only explicit state slots persist.
        store = wt.Store(self.engine)
        store.set_limits(memory_size=MEMORY, memories=1, table_elements=4096)
        store.set_fuel(20_000_000)
        linker = wt.Linker(self.engine)
        allocated = {}
        free = []
        cursor = None
        budget = 1024 * 1024

        def read(caller, p, n):
            nonlocal budget
            mem = caller.get("memory")
            if p < 0 or n < 0 or n > budget or p + n > mem.data_len(caller):
                raise ValueError("invalid output range or output budget exceeded")
            budget -= n
            return bytes(mem.read(caller, p, p + n))

        def output(caller, p, n):
            sys.stdout.buffer.write(read(caller, p, n))

        def label(caller, x, y, color, p, n):
            if n > 4096:
                raise ValueError("label too long")
            return self.draw(4, x, y, read(caller, p, n).decode("utf8"), 0, color)

        def allocate(caller, n):
            nonlocal cursor
            if not 0 < n <= MEMORY:
                return 0
            n = (n + 7) & ~7
            for i, (p, capacity) in enumerate(free):
                if capacity >= n:
                    free.pop(i)
                    allocated[p] = capacity
                    return p
            if len(free) + len(allocated) >= 4096:
                return 0
            if cursor is None:
                cursor = caller.get("__heap_base").value(caller)
            p = cursor
            if p <= 0 or p + n > MEMORY:
                return 0
            mem = caller.get("memory")
            pages = (p + n - mem.data_len(caller) + 65535) // 65536
            if pages > 0:
                mem.grow(caller, pages)
            cursor += n
            allocated[p] = n
            return p

        def release(p):
            free.append((p, allocated.pop(p)))

        def finish(status):
            raise Exit(status)

        def api(name, args, result, callback, caller=False):
            types = {"i": wt.ValType.i32(), "l": wt.ValType.i64()}
            signature = wt.FuncType(
                [types[c] for c in args], [types[c] for c in result]
            )
            linker.define_func(
                "env", "nux_" + name, signature, callback, access_caller=caller
            )

        api("write", "ii", "", output, True)
        api("exit", "i", "", finish)
        api("alloc", "l", "i", allocate, True)
        api("free", "i", "", release)
        if self.meta["mode"] == "window":
            api("app_call", "iiiiii", "i", self.draw)
            api("app_text", "iiiii", "i", label, True)
        instance = linker.instantiate(store, self.module)
        try:
            instance.exports(store)["nux_start"](store)
        except Exit as e:
            if e.args[0] != 0:
                raise ValueError(f"Nux application exited with status {e.args[0]}")
        else:
            raise ValueError("missing Nux exit")
        finally:
            store.close()
            linker.close()
        self.frame = (self.frame + 1) & 0x7FFFFFFF

    def window(self):
        import tkinter as tk

        root = tk.Tk()
        root.title(self.meta["name"])
        root.resizable(False, False)
        canvas = tk.Canvas(
            root,
            width=self.meta["width"],
            height=self.meta["height"],
            highlightthickness=0,
        )
        canvas.pack()

        def pointer(event):
            self.mouse[:2] = [event.x, event.y]

        canvas.bind("<Motion>", pointer)
        canvas.bind("<ButtonPress-1>", lambda e: self.mouse.__setitem__(2, 1))
        canvas.bind("<ButtonRelease-1>", lambda e: self.mouse.__setitem__(2, 0))
        root.bind("<KeyPress>", lambda e: self.keys.add(e.keysym_num))
        root.bind("<KeyRelease>", lambda e: self.keys.discard(e.keysym_num))
        errors = []

        def render():
            try:
                self.tick()
                canvas.delete("all")
                for op, x, y, c, d, rgb in self.commands:
                    color = f"#{rgb:06x}"
                    if op == 0:
                        canvas.delete("all")
                        canvas.configure(bg=color)
                    elif op == 1:
                        canvas.create_line(x, y, c, d, fill=color, width=2)
                    elif op == 2:
                        canvas.create_rectangle(
                            x, y, x + c, y + d, fill=color, outline=""
                        )
                    elif op == 3:
                        canvas.create_oval(
                            x - c, y - c, x + c, y + c, fill=color, outline=""
                        )
                    elif op == 4:
                        canvas.create_text(
                            x,
                            y,
                            text=c,
                            anchor="nw",
                            fill=color,
                            font=("Helvetica", 13),
                        )
                if self.again:
                    root.after(16, render)
            except Exception as e:
                errors.append(e)
                root.destroy()

        root.after(0, render)
        root.mainloop()
        if errors:
            raise errors[0]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("app", type=Path)
    p.add_argument("--inspect", action="store_true")
    p.add_argument(
        "--headless", action="store_true", help="execute one frame without a window"
    )
    args = p.parse_args()
    with args.app.open("rb") as f:
        meta, wasm = unpack(f.read(LIMIT + 1))
    if args.inspect:
        print(json.dumps(meta, sort_keys=True))
        return
    host = Host(meta, wasm)
    if meta["mode"] == "console" or args.headless:
        host.tick()
    else:
        host.window()


def cli():
    try:
        main()
    except Exception as e:
        sys.exit("nuxe: " + str(e))


if __name__ == "__main__":
    cli()
