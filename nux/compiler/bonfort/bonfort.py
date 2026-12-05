"""Bonfort offline project and dependency manager for the Nux preview."""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import tomllib
import venv
from pathlib import Path

import nuxe

HOME = Path(__file__).resolve().parent
SDK = HOME.parent / "native"
BUNDLED = {
    p.stem: p
    for folder in (SDK / "stdlib", HOME / "framework")
    for p in folder.glob("*.nux")
}
VERSION = "1.0.0"
ENGINE = "wasmtime==51.0.0"
MANIFEST = "Bonfort.toml"


def ident(name):
    if not re.fullmatch("[a-z][a-z0-9_]{0,63}", name) or name.upper() in {
        "CON",
        "PRN",
        "AUX",
        "NUL",
        *(f"{p}{i}" for p in ("COM", "LPT") for i in range(10)),
    }:
        raise ValueError("invalid package name: " + name)
    return name


def validate(m):
    if set(m) - {"package", "dependencies", "nuxe"}:
        raise ValueError("unknown manifest section")
    p = m["package"]
    if set(p) != {"name", "version", "kind"} or p["kind"] not in (
        "native",
        "app",
        "lib",
    ):
        raise ValueError("expected package name, version and kind (native/app/lib)")
    ident(p["name"])
    if not re.fullmatch(r"\d+\.\d+\.\d+", p["version"], re.ASCII):
        raise ValueError("invalid version")
    m.setdefault("dependencies", {})
    if p["kind"] == "app":
        if m["dependencies"].get("nuxe") != VERSION:
            raise ValueError("apps require the nuxe dependency")
        appmeta(m)
    elif "nuxe" in m:
        raise ValueError("nuxe settings require an app project")
    return m


def appmeta(m):
    settings = m.get("nuxe", {})
    if set(settings) - {"mode", "width", "height"}:
        raise ValueError("unknown window setting")
    return nuxe.metadata(
        dict(
            name=m["package"]["name"],
            version=m["package"]["version"],
            **({"mode": "console", "width": 640, "height": 400} | settings),
        )
    )


def read(root):
    return validate(tomllib.loads((root / MANIFEST).read_text(encoding="utf-8-sig")))


def quote(v):
    if isinstance(v, dict):
        return (
            "{ " + ", ".join(k + " = " + quote(x) for k, x in sorted(v.items())) + " }"
        )
    return json.dumps(v, ensure_ascii=False)


def render(m):
    return "\n".join(
        "["
        + section
        + "]\n"
        + "".join(k + " = " + quote(v) + "\n" for k, v in sorted(values.items()))
        for section, values in m.items()
    )


def atomic(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        f.write(data.encode() if isinstance(data, str) else data)
    try:
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


def imports(source):
    text = re.sub(r'"[^"]*"|#[^\n]*', " ", source.decode("utf-8-sig"))
    return set(re.findall(r"\buse\s+([A-Za-z_]\w*)\s*;", text))


def resolve(root, m):
    locked, modules, visiting = {}, {}, set()

    def visit(name, spec, parent):
        ident(name)
        if name in visiting or name == m["package"]["name"]:
            raise ValueError("dependency cycle: " + name)
        if isinstance(spec, str):
            if spec != VERSION or name not in BUNDLED:
                raise ValueError("unavailable bundled dependency: " + name)
            data = BUNDLED[name].read_bytes()
            version, origin = VERSION, "bundled"
            deps = {key: VERSION for key in imports(data)}
        else:
            if name in BUNDLED or set(spec) != {"path"}:
                raise ValueError("invalid local dependency: " + name)
            parent = (parent / spec["path"]).resolve()
            local = read(parent)
            p = local["package"]
            if p["kind"] != "lib" or p["name"] != name:
                raise ValueError("library name or kind mismatch: " + name)
            version, origin = (
                p["version"],
                Path(os.path.relpath(parent, root)).as_posix(),
            )
            data = (parent / "src/lib.nux").read_bytes()
            deps = local["dependencies"]
            if imports(data) - deps.keys():
                raise ValueError("undeclared import in " + name)
        data = data.removeprefix(b"\xef\xbb\xbf").replace(b"\r\n", b"\n")
        entry = dict(
            version=version,
            source=origin,
            sha256=hashlib.sha256(data).hexdigest(),
            dependencies=sorted(deps),
        )
        if name in locked:
            if locked[name] != entry:
                raise ValueError("dependency conflict: " + name)
            return
        visiting.add(name)
        for child, requirement in sorted(deps.items()):
            visit(child, requirement, parent)
        visiting.remove(name)
        locked[name] = entry
        modules[name] = data

    for name, spec in sorted(m["dependencies"].items()):
        visit(name, spec, root)
    if m["package"]["kind"] == "native" and "nuxe" in modules:
        raise ValueError("framework requires kind=app")
    lock = render(
        {"lock": {"format": 1, "direct": sorted(m["dependencies"])}, "modules": locked}
    )
    return lock, modules


def save(root, m):
    lock, _ = resolve(root, validate(m))
    atomic(root / MANIFEST, render(m))
    atomic(root / "Bonfort.lock", lock)


def new(args):
    root = Path(args.path).resolve()
    name = ident(root.name)
    if name in BUNDLED:
        raise ValueError("reserved library name")
    kind = "lib" if args.lib else "app" if args.nuxe or args.window else "native"
    m = {"package": dict(name=name, version="0.1.0", kind=kind), "dependencies": {}}
    code = 'func main(){ println("Hello from Nux"); }\n'
    if kind == "lib":
        code = f"func {name}_answer() -> int {{ return 42; }}\n"
    if kind == "app":
        m["dependencies"]["nuxe"] = VERSION
        m["nuxe"] = dict(
            mode="window" if args.window else "console", width=640, height=400
        )
    if args.window:
        m["dependencies"].update(
            {n: VERSION for n in ("canvas", "wireframe", "animation")}
        )
        code = (HOME / "window.nux").read_text()
    root.mkdir(parents=True, exist_ok=False)
    (root / "src").mkdir()
    atomic(root / "src" / ("lib.nux" if kind == "lib" else "main.nux"), code)
    atomic(root / ".gitignore", "/target/\n/.bonfort/\n")
    (root / "tests").mkdir()
    smoke = (
        f"use {name}; func main(){{ assert({name}_answer()==42); }}"
        if kind == "lib"
        else "func main(){ assert(2 + 2 == 4); }"
    )
    atomic(root / "tests/smoke.nux", smoke + "\n")
    save(root, m)
    print(root)


def python(root):
    return (
        root
        / ".bonfort/venv"
        / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    )


def build(root, m, args, test=None):
    lock, modules = resolve(root, m)
    lockfile = root / "Bonfort.lock"
    if not lockfile.is_file() or lockfile.read_text(encoding="utf8") != lock:
        raise ValueError(
            "missing or stale lockfile. Review changes and run bonfort lock."
        )
    kind = m["package"]["kind"]
    src = (root / "src" / ("lib.nux" if kind == "lib" else "main.nux")).read_bytes()
    direct = set(m["dependencies"])
    if test:
        if kind == "lib":
            name = m["package"]["name"]
            modules[name] = src.removeprefix(b"\xef\xbb\xbf")
            direct.add(name)
            kind = "app" if "nuxe" in modules else "native"
        src = test.read_bytes()
    missing = imports(src) - direct
    if missing:
        raise ValueError("undeclared imports: " + ", ".join(sorted(missing)))
    if kind == "lib":
        if args.command == "run":
            raise ValueError("cannot run a library")
        src += b"\nfunc main(){}\n"
    portable = kind == "app" or "nuxe" in modules
    compiler = os.environ.get("NUX_COMPILER", SDK / "out/nux.exe")
    target = root / "target"
    if test:
        target = target / "tests"
    if args.command not in ("check", "inspect"):
        target.mkdir(parents=True, exist_ok=True)
    envdir = root / ".bonfort"
    envdir.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=envdir) as tmp:
        work = Path(tmp)
        deps = work / "modules"
        deps.mkdir()
        for n, data in modules.items():
            (deps / (n + ".nux")).write_bytes(data)
        main = work / "main.nux"
        main.write_bytes(src)
        out = work / ("app.o" if portable else "app.exe")
        flags = ["--target", "wasm32-nuxe"] if portable else []
        if args.tiny:
            flags.append("--tiny")
        if args.command in ("check", "inspect"):
            subprocess.run(
                [compiler, args.command, main, *flags],
                env=dict(os.environ, BONFORT_MODULES=str(deps)),
                check=True,
            )
            return
        subprocess.run(
            [compiler, "object" if portable else "build", main, out, *flags],
            env=dict(os.environ, BONFORT_MODULES=str(deps)),
            check=True,
        )
        if kind == "lib":
            print("Library checked")
            return
        if portable:
            llvm = Path(
                os.environ.get(
                    "NUX_LLVM_BIN",
                    Path(os.environ.get("ProgramFiles", "")) / "LLVM/bin",
                )
            )
            wasm = work / "app.wasm"
            meta = appmeta(m)
            symbols = ["nux_exit", "nux_write", "nux_alloc", "nux_free"]
            if meta["mode"] == "window":
                symbols += ["nux_app_call", "nux_app_text"]
            allowed = work / "imports.txt"
            allowed.write_text("\n".join(symbols) + "\n")
            subprocess.run(
                [
                    llvm / "wasm-ld.exe",
                    "--no-entry",
                    "--export=nux_start",
                    "--export-memory",
                    "--export=__heap_base",
                    "--strip-all",
                    "--max-memory=33554432",
                    "--allow-undefined-file=" + str(allowed),
                    out,
                    "-o",
                    wasm,
                ],
                check=True,
            )
            data = nuxe.pack(meta, wasm.read_bytes())
        else:
            data = out.read_bytes()
        product = target / (
            (test.stem if test else m["package"]["name"])
            + (".nuxe" if portable else ".exe")
        )
        atomic(product, data)
    if args.command == "run" or test:
        runtime = python(root) if python(root).exists() else sys.executable
        command = [runtime, HOME / "nuxe.py", product] if portable else [product]
        if portable and (test or args.headless):
            command.append("--headless")
        subprocess.run(command, check=True)
    else:
        print(product)


def compiler_path():
    return os.environ.get("NUX_COMPILER", SDK / "out/nux.exe")


def formatted(data):
    """Normalize indentation and whitespace without rewriting string tokens."""
    text = data.decode("utf-8-sig")
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = []
    depth = 0
    for line in text.replace("\r\n", "\n").split("\n"):
        clean = line.strip(" \t")
        syntax = re.sub(r'"[^"]*"|#.*', "X", clean)
        if '"' in syntax or "\r" in clean:
            raise ValueError("ambiguous string or line ending; refusing to format")
        indent = depth - int(syntax.startswith("}"))
        depth += syntax.count("{") - syntax.count("}")
        if min(indent, depth) < 0:
            raise ValueError("unbalanced braces")
        lines.append("    " * indent + clean if clean else "")
    if depth:
        raise ValueError("unbalanced braces")
    while lines and not lines[-1]:
        lines.pop()
    return (newline.join(lines) + newline).encode()


def repair(path, data, root):
    """Accept a terminator repair only after the complete candidate type-checks."""
    env = os.environ.copy()
    flags = []
    modules = {}
    suffix = b""
    if root and path.resolve().is_relative_to(root.resolve()):
        m = read(root)
        lock, modules = resolve(root, m)
        if (root / "Bonfort.lock").read_text(encoding="utf8") != lock:
            raise ValueError("stale lockfile; review dependencies first")
        if m["package"]["kind"] == "app" or "nuxe" in modules:
            flags = ["--target", "wasm32-nuxe"]
        if m["package"]["kind"] == "lib":
            lib = root / "src/lib.nux"
            if path.resolve() == lib.resolve():
                suffix = b"\nfunc main(){}\n"
            else:
                modules[m["package"]["name"]] = lib.read_bytes()
    else:
        root = None
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        if root:
            deps = work / "deps"
            deps.mkdir()
            for name, content in modules.items():
                (deps / (name + ".nux")).write_bytes(content)
            env["BONFORT_MODULES"] = str(deps)
        src = work / "candidate.nux"
        for _ in range(9):
            src.write_bytes(data + suffix)
            result = subprocess.run(
                [compiler_path(), "check", src, *flags],
                env=env,
                capture_output=True,
                text=True,
                timeout=30,
            )
            if not result.returncode:
                return data
            match = re.fullmatch(r"nux: line (\d+): expected ;", result.stderr.strip())
            if not match:
                raise ValueError(f"{path}: {result.stderr.strip()}")
            lines = data.splitlines(keepends=True)
            i = int(match[1]) - 2
            if i < 0 or i >= len(lines):
                break
            # Never alter comments, quoted text, block headers or multiline expressions.
            line = lines[i].rstrip(b"\r\n")
            if not re.fullmatch(
                rb'\s*(?:let |var |const |return |[A-Za-z_]\w*\()[^#";{}]*[\w)\]]', line
            ):
                break
            lines[i] = line + b";" + lines[i][len(line) :]
            data = b"".join(lines)
    raise ValueError(f"{path}: ambiguous or excessive missing semicolons; fix manually")


def format_files(root, args):
    import difflib

    files = (
        [args.file]
        if args.file
        else sorted(
            path
            for folder in ("src", "tests")
            for path in (root / folder).rglob("*.nux")
        )
    )
    if not files:
        raise ValueError("no source files")
    pending = []
    for path in files:
        if (
            path.suffix != ".nux"
            or path.is_symlink()
            or (not args.file and not path.resolve().is_relative_to(root.resolve()))
        ):
            raise ValueError("expected a project source file")
        before = path.read_bytes()
        after = formatted(before)
        if args.command == "fix":
            after = repair(path, after, root)
        if before != after:
            pending.append((path, before, after))
    apply = args.apply if args.command == "fix" else not args.check
    for path, before, after in pending:
        if apply:
            if path.read_bytes() != before:
                raise ValueError(f"file changed: {path}")
            atomic(path, after)
            print("formatted", path)
        else:
            print("would format", path)
            for line in difflib.unified_diff(
                before.decode("utf-8-sig").splitlines(),
                after.decode().splitlines(),
                lineterm="",
            ):
                print(line)
    if pending and args.command == "fmt" and args.check:
        raise SystemExit(1)
    if not pending:
        print("Formatting is clean.")


def doctor(root, args):
    results = []

    def probe(name, fn, hint):
        try:
            results.append(dict(name=name, ok=True, detail=str(fn())))
        except Exception as e:
            results.append(dict(name=name, ok=False, detail=f"{e}. {hint}"))

    def invoke(*args):
        p = subprocess.run(args, capture_output=True, text=True, timeout=30)
        if p.returncode:
            raise ValueError((p.stderr or p.stdout).strip() or str(p.returncode))
        return p.stdout.strip()

    compiler = compiler_path()
    probe("compiler", lambda: invoke(compiler, "version"), "Check NUX_COMPILER")

    def smoke():
        with tempfile.TemporaryDirectory() as temp:
            src = Path(temp) / "probe.nux"
            src.write_text("func main(){let n=7; println(n);}")
            if invoke(compiler, "run", src, "--tiny") != "7":
                raise ValueError("unexpected result")
        return "compiled, linked and ran a temporary native program"

    probe(
        "LLVM and native linker", smoke, "Check NUX_LLVM_BIN and the installed preview"
    )
    if root:

        def project():
            m = read(root)
            lock, _ = resolve(root, m)
            if (root / "Bonfort.lock").read_text(encoding="utf8") != lock:
                raise ValueError("stale lock")
            src = (
                root
                / "src"
                / ("lib.nux" if m["package"]["kind"] == "lib" else "main.nux")
            )
            missing = imports(src.read_bytes()) - m["dependencies"].keys()
            if missing:
                raise ValueError("undeclared imports " + str(sorted(missing)))
            return root

        probe(
            "project",
            project,
            "Review Bonfort.toml and dependencies before running nux lock",
        )
    if not root or (results[-1]["ok"] and read(root)["package"]["kind"] == "app"):
        llvm = Path(
            os.environ.get(
                "NUX_LLVM_BIN", Path(os.environ.get("ProgramFiles", "")) / "LLVM/bin"
            )
        )
        probe(
            "portable linker",
            lambda: invoke(llvm / "wasm-ld.exe", "--version"),
            "Check NUX_LLVM_BIN",
        )
        runtime = python(root) if root and python(root).exists() else sys.executable
        probe(
            "Nuxe engine",
            lambda: invoke(
                runtime,
                "-I",
                "-c",
                "import wasmtime, importlib.metadata as m; print(m.version('wasmtime'))",
            ),
            "Run bonfort env inside the app project",
        )
        if not root or appmeta(read(root))["mode"] == "window":
            probe(
                "Tk",
                lambda: invoke(
                    runtime, "-I", "-c", "import tkinter; print(tkinter.TkVersion)"
                ),
                "Install Python with Tk support",
            )
    if args.json:
        print(json.dumps(results, indent=2))
    else:
        for result in results:
            print(
                "PASS" if result["ok"] else "FAIL",
                result["name"],
                "-",
                result["detail"],
            )
    if not all(r["ok"] for r in results):
        raise SystemExit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    create = sub.add_parser("new")
    create.add_argument("path")
    group = create.add_mutually_exclusive_group()
    for flag in ("lib", "nuxe", "window"):
        group.add_argument("--" + flag, action="store_true")
    sub.add_parser("doctor").add_argument("--json", action="store_true")
    for command, option in (("fix", "--apply"), ("fmt", "--check")):
        fmt = sub.add_parser(command)
        fmt.add_argument("file", nargs="?", type=Path)
        fmt.add_argument(option, action="store_true")
    for cmd in ("build", "run", "test", "check", "inspect"):
        p = sub.add_parser(cmd)
        p.add_argument("--tiny", action="store_true")
        if cmd in ("test", "inspect"):
            p.add_argument("file", type=Path, nargs="?")
        if cmd == "test":
            p.add_argument("--filter", default="", help="match test filename substring")
            p.add_argument("--list", action="store_true")
        if cmd == "run":
            p.add_argument("--headless", action="store_true")
    for cmd in ("add", "remove"):
        p = sub.add_parser(cmd)
        p.add_argument("name")
        if cmd == "add":
            p.add_argument("--path", type=Path)
    for cmd in ("list", "tree", "lock"):
        sub.add_parser(cmd)
    sub.add_parser("env").add_argument(
        "--wheels", type=Path, help="install engine offline from this directory"
    )
    args = parser.parse_args()
    cmd = args.command
    if cmd == "new":
        return new(args)
    if cmd == "list":
        print("\n".join(sorted(BUNDLED)))
        return
    cwd = Path.cwd()
    root = next((d for d in (cwd, *cwd.parents) if (d / MANIFEST).is_file()), None)
    if cmd == "doctor":
        return doctor(root, args)
    if cmd in ("fmt", "fix") and (args.file or root):
        return format_files(root, args)
    if cmd == "inspect" and args.file:
        if args.file.suffix != ".nuxe":
            raise ValueError("expected .nuxe bundle")
        with args.file.open("rb") as stream:
            blob = stream.read(nuxe.LIMIT + 1)
        meta, wasm = nuxe.unpack(blob)
        print(
            json.dumps(
                dict(
                    metadata=meta,
                    wasm_bytes=len(wasm),
                    sha256=hashlib.sha256(blob).hexdigest(),
                ),
                indent=2,
            )
        )
        return
    if cmd == "test" and args.file:
        if args.file.suffix != ".nux" or not args.file.is_file():
            raise ValueError("expected .nux test")
        if args.filter not in args.file.stem:
            raise ValueError("no matching test")
        if args.list:
            print(args.file)
            return
        if root and args.file.resolve().parent == (root / "tests").resolve():
            build(root, read(root), args, args.file.resolve())
        else:
            subprocess.run(
                [compiler_path(), "run", args.file, *(["--tiny"] if args.tiny else [])],
                check=True,
            )
        print("passed", args.file)
        return
    if root is None:
        raise ValueError("no Bonfort.toml found")
    m = read(root)
    if cmd == "env":
        if not python(root).exists():
            venv.EnvBuilder(with_pip=True).create(root / ".bonfort/venv")
        if m["package"]["kind"] == "app":
            opts = (
                ["--no-index", "--find-links", str(args.wheels.resolve())]
                if args.wheels
                else []
            )
            subprocess.run(
                [
                    python(root),
                    "-m",
                    "pip",
                    "install",
                    "--only-binary=:all:",
                    *opts,
                    ENGINE,
                ],
                check=True,
            )
        print(python(root))
    elif cmd == "test":
        cases = [
            p for p in sorted((root / "tests").glob("*.nux")) if args.filter in p.stem
        ]
        if not cases:
            raise ValueError("no matching tests/*.nux programs found")
        if args.list:
            for case in cases:
                print(case.name)
            return
        failures = 0
        for test in cases:
            try:
                build(root, m, args, test)
                print("passed", test.name, flush=True)
            except (ValueError, subprocess.CalledProcessError) as exc:
                failures += 1
                print("failed", test.name, exc, file=sys.stderr)
        print(f"{len(cases) - failures} passed, {failures} failed")
        if failures:
            raise SystemExit(1)
    elif cmd in ("check", "inspect"):
        if cmd == "inspect":
            print(render(m), flush=True)
        build(root, m, args)
        if cmd == "check":
            for case in sorted((root / "tests").glob("*.nux")):
                print("Checking", case.name, flush=True)
                build(root, m, args, case)
    elif cmd in ("build", "run"):
        build(root, m, args)
    elif cmd in ("lock", "tree"):
        lock, _ = resolve(root, m)
        if cmd == "lock":
            atomic(root / "Bonfort.lock", lock)
        else:
            print(lock)
    else:
        name = ident(args.name)
        if cmd == "remove":
            del m["dependencies"][name]
        else:
            if name == "nuxe" and m["package"]["kind"] == "native":
                m["package"]["kind"] = "app"
                m["nuxe"] = {"mode": "console"}
            m["dependencies"][name] = (
                {"path": Path(os.path.relpath(args.path.resolve(), root)).as_posix()}
                if args.path
                else VERSION
            )
        save(root, m)


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        sys.exit("bonfort: " + str(e))
