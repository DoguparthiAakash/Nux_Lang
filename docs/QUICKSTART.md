# Nux Quickstart: your first program in 5 minutes

Nux is a Rust-style systems language with two goals:

1. **Extreme resource efficiency** — the design budget is < 2% of the
   resource unit that a Rattle-class runtime spends (15%) and a
   Rust-class runtime spends (30%). The toolchain enforces this with
   per-program budget gates (see `lib/lang/measure.nux`).
2. **Easy to learn** — the whole expression core is 4 keywords and
   11 operators. If you know any C-family language, you already know
   Nux's syntax.

## 1. Write a program

```nux
fn main(x) {
    let y = x % 10;
    y = y * 2;
    return y >= 0;
}
```

That is the entire grammar you need to start:

| Construct | Syntax | Meaning |
|-----------|--------|---------|
| function  | `fn name(params) { ... }` | params occupy registers 0..n-1 |
| binding   | `let name = expr;`        | new local, sequential register |
| assign    | `name = expr;`            | writes an existing local/param |
| return    | `return expr;`            | returns one i64 value |
| comment   | `# rest of line`          | like `//` in C |

Operators, tightest-binding first:

```
*  /  %        multiply, divide, remainder
+  -           add, subtract
<  <=  >  >=   comparisons (yield 1 or 0)
== !=          equality
-  ! (unary)   negate, logical/bitwise not
```

## 2. Choose how it runs

Nux profiles decide *how* a program works. Four presets cover
everything:

```sh
nuxc --preset=dev app.nux         # interpreter, O0, direct I/O
nuxc --preset=release app.nux     # compile, O2, replay I/O
nuxc --preset=hermetic app.nux    # CI: closed I/O, fixed seed
nuxc --preset=embedded app.nux    # riscv32 bare metal, 1 MiB
```

Fine-tune with flags (last one wins):

```sh
nuxc --mode=compile --target=aarch64 -O2 --io=replay --budget-steps=1000000 app.nux
```

## 3. Check your resource budget

The `measure` stage scores every program against the efficiency
budgets (10000 bp = 100%):

| Runtime | Budget |
|---------|--------|
| Rattle-class | 1500 bp (15%) |
| Rust-class   | 3000 bp (30%) |
| **Nux target** | **< 200 bp (< 2%)** |

If a program misses the gate, the toolchain tells you exactly which
component overshot and how to fix it:

```
stats: folded=... dead=... lowered=... pressure=...
advice: use -O2 (tick-heavy)
```

Deterministic tuning rules:
- code or ticks too high -> build with `-O2`
- heap too high -> try `--target=riscv32` (4-byte slots)
- stack too high -> halve `--depth`

## 4. Why Nux is small

- **5-byte instructions.** Every IR instruction packs into 5 bytes
  (`lang/compact.nux`), typically under 30% of its text size and
  orders of magnitude under native code images.
- **Zero dependencies.** The standard library is self-hosted
  (`lib/`), so programs carry no runtime baggage.
- **Deterministic execution.** No hidden allocators, no background
  threads, no wall clocks. What you budget is what you spend.
- **Sandbox budgets.** Steps, memory, and call depth are first-class
  profile fields — overspending is impossible by construction.

## 5. Next steps

- `lib/lang/runtime.nux` — all profile flags
- `lib/lang/target.nux` — supported targets (x86-64, aarch64, riscv32)
- `packaging/README.md` — installers for Linux, macOS, Windows
- `lib/lang/driver.nux` — the compile pipeline and its exit codes
