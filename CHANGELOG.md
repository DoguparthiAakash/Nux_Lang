# Changelog

Every entry says what changed and why it matters to somebody using the language. A changelog that lists commits is a
changelog nobody reads.

## 0.5.0

The first release with a complete toolchain path from source to image, five platform packages, and CI.

### Language

- **Enums** — `enum Color : u8 { Red, Green = 5, Blue }`. Members are compile-time constants, so an enum costs nothing at
  run time. Explicit discriminants are honoured, which makes an enum usable for a register value or a wire constant.
- **Range loops** — `for (i in 0..count)`. Half-open, and the bound is evaluated once before the loop, so a body cannot
  change the trip count. That is what the WCET analysis needs.
- **The prelude** — `assert`, `ensure`, `unreachable`, `todo` as library functions rather than builtins. `assert` stays in
  release builds.
- **Selective imports** — `from "core/sys" import write, read as rd`, plus `import "x" as ns`.
- **Editions** — `@[edition(2024)]` pins a module to the rules it was written for, and an undeclared file defaults to the
  oldest edition rather than the newest.
- **Safety profiles** — P0 pragmatic, P1 flight, P2 MISRA-strict, P3 verifiable, enforced by `nux check`.

### Toolchain

- **Native code generation** — MIR, linear-scan allocation, RISC-V and Thumb-1 instruction selection, an encoder that emits
  machine code without an assembler, a disassembler that checks it, and an image writer that produces ELF, flat binary and
  Intel HEX.
- **Analyses** — worst-case stack with the chain written out, static WCET, footprint against a declared budget, and liveness
  with dead values and interference.
- **Optimisation** — constant folding and dead value elimination, both of which provably cannot change behaviour, and
  nothing else.
- **Hardware as data** — a machine description names the memory map, peripherals with their register fields, vectors and the
  operations a part executes natively. A new part is a description, not a port.
- **Portable drivers** — one UART driver and one GPIO driver for every described part, resolved by field name.
- **Device audit** — every device access checked against the description: undescribed registers, width mismatches, writes to
  read-only registers.
- **Simulator** — a functional RV32I simulator, so emitted bytes can be executed and checked rather than only inspected.
- **Interpreter** — `nux run` executes MIR directly, with a step budget and traps instead of hangs.

### Standard library

33 modules in `lib/nuxstd`, all pure Nux, with `core/sys` as the only place that touches the machine:

`result`, `sys`, `mem`, `fmt`, `string`, `vec`, `io`, `panic`, `test`, `hash`, `arena`, `bitmap`, `sort`, `math`, `time`,
`fs`, `log`, `bytes`, `json`, `encoding`, `net`, `ptr`, `map`, `args`, `ringbuf`, `checksum`, `csv`, `ini`, `graph`,
`hmac`, `prelude`, `atomic`, `mmio`.

Plus `lib/nuxstd/bare` (startup, vectors, syscalls, clock, watchdog, self test, NVM, scheduler, flash) and `lib/nuxstd/tiny`
(the runtime for parts measured in kilobytes).

### Data stack

`lib/nuxml` — tensors, statistics, linear algebra, dataframes, autograd, features, decision trees, k-means, evaluation
metrics and versioned model files. Fixed point throughout, so a result is identical on a part with no FPU.

### Packaging

- Five installers: Linux (`.tar.gz` and `.deb`), macOS, BSD, generic POSIX and Windows (`.zip` with PowerShell).
- No sudo, no silent profile edits, idempotent, and reversible — every path is recorded in a manifest.
- `SHA256SUMS` beside every package.

### Known limits

- **The seed is not pinned.** `bootstrap/stage0.lock` says `sha256 = PENDING` and `nux self verify` fails by design. The
  toolchain builds itself once that hash is filled in; until then the packages install sources.
- **The pipeline has not been executed.** Every stage is verified by construction, cross-reference and, for code
  generation, by the simulator — but no complete build has run end to end.
- **No floating point anywhere.** Deliberate, and stated in `docs/FOOTPRINT.md` with the range and resolution it costs.
