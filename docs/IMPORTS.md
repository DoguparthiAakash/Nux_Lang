# Importing Libraries in Nux

Nux programs pull in library code with **import statements at the top of the file**, one per line, before any other code. Imports are resolved entirely at compile time — there is no dynamic loader, no runtime search path, and no external dependencies, which keeps binaries small and startup instant.

## The three import forms

### 1. Plain import — bring in a whole module

```nux
import "std.math";

func main() {
    var m = max(3, 9);      # callable directly, no prefix
    var r = sqrt(144);
}
```

Every symbol the module exports becomes available unqualified. Use this for your workhorse modules where prefixing would just add noise.

### 2. Aliased import — namespaced under a name you choose

```nux
import "std.io" as io;
import "std.io" as screen;   # same module, second namespace

func main() {
    io.println("hello");
    screen.print_hex(0xFF);
}
```

Symbols stay behind the alias. Use this when two modules export similarly named functions and you want call sites to be self-documenting, or when importing the same module under a shorter name (`"std.io" as io`).

### 3. Selective import — pull in only named symbols

```nux
from "std.string" import { len, eq };

func main() {
    var n = len("nux");
}
```

Only the listed symbols are bound. If the module does not export one of them, the compiler rejects the file with a `missing symbol` diagnostic before any codegen runs — typos never reach runtime.

## How module paths resolve

A dotted path maps one-to-one onto a file under `lib/`:

| Import path | File | Contents |
| --- | --- | --- |
| `"std.math"` | `lib/std/math.nux` | abs/min/max/pow/sqrt/gcd... |
| `"std.io"` | `lib/std/io.nux` | VGA text output, print/println/hex/bin |
| `"std.mem"` | `lib/std/mem.nux` | alloc/free/realloc/align helpers |
| `"std.string"` | `lib/std/string.nux` | len/eq/concat/find/u32_to_str |
| `"std.hw"` | `lib/std/hw.nux` | port I/O, MMIO, PIC, rdtsc |
| `"hw.riscv"` | `lib/hw/riscv.nux` | RV32I assembler + emulator |
| `"lang.engine"` | `lib/lang/engine.nux` | IR virtual machine |
| `"lang.modules"` | `lib/lang/modules.nux` | the import system itself |

Rule: `"a.b.c"` → `lib/a/b/c.nux`. Path segments accept lowercase letters, digits, underscore and the dot separator only.

## What the compiler does with imports

The module system (`lib/lang/modules.nux`) runs as a pure compile-time pass:

1. **Parse** — every `import` / `from` line is parsed into a declaration (path, alias, kind, symbol list).
2. **Resolve** — each dotted path is mapped to its file location and looked up in the module registry.
3. **Validate** — selective imports are checked against the module's export list; unknown symbols are a hard error.
4. **Order** — the dependency graph is traversed depth-first and modules are emitted in dependency-first (post) order, so a module is always compiled before anything that imports it.
5. **Cycle check** — if the graph contains a cycle (`a → b → a`), compilation stops with `import cycle detected at a`.

## Modules importing modules

Library files themselves use the same syntax, and the compiler chains the whole graph automatically:

```nux
# inside lib/std/math.nux
import "std.mem";     # math uses mem helpers internally
```

A program that imports `"std.math"` therefore links `std.mem` first, then `std.math`, then the program — no manual ordering is ever needed.

## Quick reference

| Goal | Form |
| --- | --- |
| Use a module's functions directly | `import "std.math";` |
| Avoid name clashes / self-document calls | `import "std.io" as io;` |
| Keep the namespace small | `from "std.string" import { len, eq };` |
| Find where a module lives | `"x.y" → lib/x/y.nux` |
| See it implemented | `lib/lang/modules.nux` |
| Runnable demo | `examples/imports.nux` |
