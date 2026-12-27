# Nux Learning Path

From zero to shipping Nux programs in four stages. Every stage has a
goal, a reading list, exercises, and a checkpoint. All runnable code
below works in the [Playground](playground.html) — open it in a second
tab and type along.

Total time for a programmer who already knows one language: about a
weekend. For a first language: two to three weeks.

Nux is deliberately small: **4 keywords** (`fn`, `let`, `while`, `if`
plus `return`/`print` builtins) and **11 operators**. The whole grammar
fits on one page — see [QUICKSTART.md](QUICKSTART.md).

---

## Stage 0 — Setup and first run (30 minutes)

**Goal:** run your first Nux program three ways.

1. Open the [Playground](playground.html). The default program is
   already loaded. Press **Run** (or Ctrl+Enter).
2. Install the CLI:
   - Linux/macOS: `curl -fsSL https://raw.githubusercontent.com/DoguparthiAakash/Nux_Lang/main/install.sh | bash`
   - Windows: run `Install Nux.bat`
3. Run locally: `nux run hello.nux`
4. Enter the REPL: `nux repl` and evaluate `1 + 2 * 3`.

**Checkpoint:** you can run `hello.nux` in the browser, the CLI, and
evaluate expressions in the REPL.

**Read:** [QUICKSTART.md](QUICKSTART.md)

---

## Stage 1 — Core language (2–4 hours)

**Goal:** write programs with variables, loops, branches, and functions
without consulting the docs.

| Concept | Syntax | Example |
|---|---|---|
| Binding | `let name = expr;` | `let x = 10;` |
| Function | `fn f(a, b) { ... }` | `fn add(a, b) { return a + b; }` |
| Loop | `while (cond) { ... }` | `while (n > 0) { let n = n - 1; }` |
| Branch | `if (cond) { ... } else { ... }` | `if (x % 2 == 0) { ... }` |
| Comment | `# text` | `# this is a comment` |

Operators, tightest to loosest binding: `*` `/` `%` → `+` `-` →
`<` `>` `<=` `>=` → `==` `!=` → `&&` → `||`.

**Exercises** (do them in the Playground):
1. Print the numbers 1 to 10, one per line.
2. Print the sum 1 + 2 + ... + 100.
3. Write `fn max2(a, b)` returning the larger of two numbers.
4. FizzBuzz from 1 to 15 (see [EXAMPLES.md](EXAMPLES.md) §3).
5. Write `fn is_prime(n)` and print all primes below 100.

**Checkpoint:** all five exercises produce correct output.

**Read:** [EXAMPLES.md](EXAMPLES.md) §1–5

---

## Stage 2 — The Nux model: safety and determinism (3–5 hours)

**Goal:** understand *why* Nux feels different: errors are values, not
exceptions, and programs are reproducible.

Key ideas:

1. **No exceptions.** Fallible operations return `Result<T, E>`:
   `Ok(value)` or `Err(reason)`. Missing data is `Option<T>`:
   `Some(value)` or `None`. You must handle both — the compiler
   refuses programs that ignore an `Err`.
2. **Checked arithmetic.** `9223372036854775807 + 1` is a trap
   (`overflow: add`), not a silent wrap. Release profiles may opt into
   wrapping; dev profiles never do.
3. **Determinism.** No wall clocks, no randomness (the stdlib ships a
   seeded `xorshift64*`), fixed-point money (`micro = 1e-6`,
   `bp = 1e-4`), and sorted output in collection APIs. Same input,
   same output, any machine.
4. **Resources are counted.** The engine enforces a step budget:
   infinite loops fail loudly instead of hanging. See
   [FOOTPRINT.md](FOOTPRINT.md) — Nux's own budget target is under
   200 bp of baseline, versus ~1500 bp for Rattle-style runtimes.

**Exercises:**
1. Write `fn safe_div(a, b) -> Result<i64, String>` that returns
   `Err("division by zero")` when `b == 0`, and call it with `b = 0`.
2. Write `fn find(xs, target) -> Option<i64>` returning the index or
   `None`; call it with a miss and handle it.
3. Modify [EXAMPLES.md](EXAMPLES.md) §8 to wrap instead of trap
   (`nux run --profile release`).
4. Write the fixed-point savings program (§9) and compute 10000 at
   5.00% for 10 years.

**Checkpoint:** you can explain to a colleague why Nux has no
`try`/`catch` and no `NaN`.

---

## Stage 3 — The pipeline and the engine (4–6 hours)

**Goal:** know what happens between your source file and a running
program — and be able to reason about the machine.

The 5-stage pipeline (`lib/lang/driver.nux`):

```
source → parse (lexer + recursive descent)
       → lower (IR, constant folding, O0/O1/O2)
       → regalloc (linear scan, farthest-end spill)
       → engine (IR VM, budgets, checked ops)
```

Concepts to study, with the module that implements each:

| Concept | Module |
|---|---|
| Tokens and AST | `lib/lang/parse.nux` |
| 27-op IR and lowering | `lib/lang/compile.nux` |
| Constant folding at O1/O2 | `lib/lang/compile.nux` |
| Register allocation, spilling | `lib/lang/regalloc.nux` |
| Checked arithmetic, traps | `lib/lang/engine.nux` |
| Step budgets, profiles | `lib/lang/runtime.nux` |
| Backends: x86_64 / aarch64 / RV32 / wasm | `lib/lang/target.nux`, `lib/lang/wasm.nux` |
| Compact bytecode ("NUXC") | `lib/lang/compact.nux` |

**Exercises:**
1. `nux run --emit=ir examples/fib.nux` — read the IR for `fib`; find
   the `LABEL`, `BR`, `JMP` instructions that the lowering produced.
2. `nux run --emit=stats examples/fib.nux` — compare instruction
   counts at O0 vs O2.
3. Write a 5-instruction IR by hand (LOADI, ADD, RET) and predict the
   return value before running it.
4. Explain why `regs[ins.b]` in `engine.nux` is guarded by an
   `is_b_imm` flag.

**Checkpoint:** given a small Nux function, you can write out its IR
by hand and step the engine on paper.

---

## Stage 4 — Real programs and contributing (ongoing)

**Goal:** build something and give back.

1. **Build:** pick a project that fits Nux's sweet spot — deterministic
   simulation, parsers, protocol codecs, embedded logic. Suggested
   order: tokenizer for a config format → JSON encoder/decoder →
   virtual machine for a toy bytecode.
2. **Benchmark honestly:** `nux measure` reports resource accounting
   against the rattle=1500bp / rust=3000bp baselines. Keep your
   programs under the Nux 200bp target or read the `advise` output.
3. **Contribute:** the standard library is self-hosted in
   `lib/` — every module has a self-test function and zero external
   dependencies. Good first modules: bit utilities, text splitting,
   a small arena allocator.
4. **Cross-compile:** `nux build --target aarch64` and
   `nux build --wasm` produce binaries for the other backends; the
   playground runs the same IR on the web.

**Checkpoint:** one merged PR into `lib/` with a self-test.

---

## Where to go next

- [QUICKSTART.md](QUICKSTART.md) — the language in 5 minutes
- [EXAMPLES.md](EXAMPLES.md) — ten worked programs
- [ARCHITECTURE.md](ARCHITECTURE.md) — compiler internals
- [FOOTPRINT.md](FOOTPRINT.md) — resource model and budgets
- [DIAGNOSTICS.md](DIAGNOSTICS.md) — reading compiler errors
- [Playground](playground.html) — run code without installing
