# Learning Path — Nux from zero to native

Goal: a working Nux developer in ~2 weeks at ~1 hour/day. Every step ends with something running.
Open the [playground](../playground/index.html) to run every snippet instantly, or use `nux run` locally.

## Stage 0 — Setup (15 min)

1. Read `docs/QUICKSTART.md` (5-minute tour: 4 keywords + 11 operators).
2. Install: `brew install nux` or `curl -fsSL https://raw.githubusercontent.com/DoguparthiAakash/Nux_Lang/main/install.sh | sh`.
3. Verify: `nux run examples/hello.nux`.

**Checkpoint:** `hello, Nux!` on your screen.

## Stage 1 — Variables, functions, control flow (2 days)

- Day 1: `let`, type annotations, `fn` with parameters and returns — study `examples/hello.nux`, `examples/fibonacci.nux`.
- Day 2: `while`, `if`/`else if`, `mod` — study `examples/fizzbuzz.nux`. Then write FizzBuzz to 100 yourself.

**Checkpoint:** FizzBuzz 1..100, zero warnings.

## Stage 2 — Safety model (2 days) — the core differentiator

- Day 3: checked arithmetic. Run `examples/checked_math.nux` and read the trap: `10 / 0` halts deterministically — no undefined behavior, no accidental wrapping.
- Day 4: bounds checking. Run `examples/primes.nux`; then deliberately index out of bounds and read the deterministic trap message.

**Checkpoint:** you can explain why a Nux program can never have silent integer overflow or silent out-of-bounds access.

## Stage 3 — Errors without exceptions (2 days)

- Day 5: `Result<T, E>`, `Ok`/`Err` — study `examples/result.nux`.
- Day 6: `match` exhaustive handling; `Option` for absence.

**Checkpoint:** rewrite `divide` so every call site handles both arms.

## Stage 4 — Compilation pipeline (3 days)

- Day 7: interpret vs compile: `nux run` vs `nux run --emit=ir` — read the 27-op IR (`lib/lang/compile.nux`).
- Day 8: register allocation (`lib/lang/regalloc.nux`): run `--emit=stats` and see spill counts.
- Day 9: targets: wasm32 (`lib/lang/wasm.nux`), x86_64/aarch64/riscv32 (`lib/lang/target.nux`, `lib/hw/riscv`).

**Checkpoint:** one source file, three emitted backends, identical output.

## Stage 5 — Advanced (3 days)

- Day 10: FFI and C-ABI (`lib/interop/ffi`): three calling conventions, ownership ledger.
- Day 11: packed IR (`lib/lang/compact.nux`): 5 bytes per instruction, round-trip decode.
- Day 12: resource accounting (`lib/lang/measure.nux`): why Nux stays under 2% vs Rattle's 15% and Rust's 30%.

**Checkpoint:** measure one of your own programs against the gate and read the `advise` output.

## Stage 6 — Build something (1 week, ongoing)

Pick one: a deterministic CLI tool, a tiny interpreter of your own, or contribute an example to `examples/`.
Rules for contributions: single concept, under 30 lines, deterministic output.

## Where things live

| Topic | File |
| --- | --- |
| quick syntax tour | `docs/QUICKSTART.md` |
| engine / VM semantics | `lib/lang/engine.nux` |
| parser | `lib/lang/parse.nux` |
| IR + lowering | `lib/lang/compile.nux` |
| register allocation | `lib/lang/regalloc.nux` |
| wasm backend | `lib/lang/wasm.nux` |
| driver pipeline | `lib/lang/driver.nux` |
| runtime modes | `lib/lang/runtime.nux` |
| resource gate | `lib/lang/measure.nux` |
| online runner | `playground/index.html` |
