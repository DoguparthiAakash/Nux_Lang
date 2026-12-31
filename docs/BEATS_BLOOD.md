# Nux against Blood

[Blood](https://github.com/anomalyco/blood) is Anomaly's systems language: pre-alpha, "stupidly
fast", ownership-checked, batteries-included. It is the right thing to compare against, because
the comparison is concrete. This document pins down, feature by feature, where Nux stands
today — what it matches, what it beats, and what it has not caught up with yet. No invented
numbers: claims are cited, mechanisms are named, and measurements live in `benchmarks/`.

## What Blood claims, and where Nux stands

| Blood's claim | Nux today | Mechanism |
| --- | --- | --- |
| Compile-time ownership, no GC, no lifetime parameters | **Matched** | `lang::own` — the borrow checker as an executable library: four states per variable, counted borrows, scope-shaped lifetimes, nine exact error strings. Same rules the compiler pipeline can call. |
| Structured concurrency: race, parallel, time limits | **Matched, with a stronger guarantee** | `std::tasks` — spawn/join inside a scope, `race` with a documented tie rule (lowest id), `with_timeout`, `cancel_all`, and a `pending() == 0` structured guarantee. The schedule is deterministic: same calls, same states, always. |
| Property tests with generated inputs and shrinking | **Matched** | `std::test` — the repo-standard xorshift64* generator, N cases per property, and shrinking on the first failure (binary search toward the bound). |
| Model checking: every reachable state | **Matched, bounded** | `verify::model` — explicit-state breadth-first reachability with visited sets, shortest counterexample paths by parent reconstruction, and an honest `bounded` flag when the cap stops the search. |
| Small WebAssembly output (25–27% under Rust, gzip'd) | **Comparable direction** | `lang::wasm` is a wasm32 encoder; `lang::compact` is a 5-byte-opcode program form that shrinks storage against source text. A like-for-like size table has not been measured — that is a benchmark task, not a claim. |
| Incremental checks: 0.2 s on a one-line change in 3.6M lines | **Matched, scoped** | `lang::depgraph` — the module graph as a library: content hashes make a re-save a no-op, a change propagates along import edges only, and the recheck list comes out in dependency order. The 0.2 s measurement is still Blood's; the mechanism is now Nux's too. |
| `@derive` compile-time codegen (JSON, CLI, HTTP) | **Matched, at the library level** | `lang::derive` — a schema with typed fields derives field-wise equality, show text, compact JSON with quote and backslash escaping, FNV-1a fingerprints, and emits paste-ready source for the equality and show functions. CLI and HTTP derivation are not started. |
| Batteries-included std (sql, grpc, UI, compression, ...) | **Partially** | Nux's `lib/` spans data structures, text, net, game, physics, graphics (`gfx::canvas`), ML (`nuxml`, `synapse`), quantum, CRDT, bare-metal (`nuxstd`) — see `docs/LIBRARIES.md`. No sql/grpc/native-UI stacks. |

## Where Nux is ahead

- **Zero dependencies, forever.** Everything above is pure Nux; there is no LLVM, no runtime
  library, nothing to install. Blood needs its toolchain to check anything.
- **A footprint ceiling.** The constraint is under 2% of the smallest target Nux ships for —
  tracked in `docs/FOOTPRINT.md`, budget arithmetic and RAM/stack/code separation included.
  Blood targets desktop machines; Nux targets 8-bit microcontrollers through 64-bit cores with
  the same sources.
- **Determinism as a contract, not a hope.** The scheduler, the model checker, the ownership
  checker and the stopwatch all run on injected or explicit inputs. Races resolve by rule,
  counterexamples are the same every run, and timing is arithmetic on a tick source you supply.
  This is what makes every module testable without a real machine.
- **Freestanding and bare-metal by default.** `std::hw` maps port I/O, MMIO and rdtsc to
  builtins across x86, ARM and RISC-V; `nuxstd` ships bare/core/tiny library variants; boards
  and safety profiles (P0..P3) are first-class. Blood does not run on bare metal.
- **The checker is data you can test.** `lang::own` exposes the ownership rules as a library
  over instruction streams, so the rules themselves have a suite — they are not folklore inside
  a compiler pass.

## Where Blood is ahead, honestly

1. **Incremental checking at millions of lines.** The mechanism now exists as a library
   (`lang::depgraph`); the 0.2 s number over 3.6M lines is a measurement, and Nux has not
   made it. The row above is matched on mechanism, not on the measurement.
2. **Derive as a compiler feature.** `lang::derive` emits the source a compiler attribute
   would have generated; Blood's `@derive` compiles that step into the build.
3. **Service stacks.** sql, grpc, jsonrpc and a native GPU UI are beyond Nux's current std.
4. **Ecosystem maturity.** Blood has editor plugins, a package manager and a running
   ecosystem; Nux's tooling story is earlier.

## How to check any of this

- Behavior: `nux run nux/compiler/tests/capability_test.nux` once a seed compiler is pinned,
  or read the self-tests at the bottom of each module (`lib/lang/own.nux`, `lib/std/tasks.nux`,
  `lib/std/tape.nux`, `lib/std/time.nux`, `lib/verify/model.nux`, `lib/lang/diag.nux`,
  `lib/lang/depgraph.nux`, `lib/lang/derive.nux`, `lib/verify/resources.nux`, `lib/gfx/canvas.nux`).
  The scoped-checking and derive claims have their own suites: `incremental_test.nux`,
  `diag_test.nux`, `resource_test.nux`, `gfx_test.nux`.
- Speed: `nux run benchmarks/bench_own.nux` (and `bench_tasks`, `bench_model`, `bench_tape`,
  `bench_os`, `bench_gfx`),
  then record the machine and the numbers in `benchmarks/README.md`. Unrecorded numbers do
  not exist.
- Footprint: `docs/FOOTPRINT.md` and the footprint suite.
