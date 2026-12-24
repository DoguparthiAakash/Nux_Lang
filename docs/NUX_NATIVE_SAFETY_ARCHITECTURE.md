# Nux Native Safety Architecture

**Status:** design + first implementation slice
**Scope:** native (engine-free) execution, safety profiles, fault-tolerant runtime libraries, validation and support tooling.

---

## 1. What this document fixes

The v2.0 specification (`nux/SYNTAX_SPECIFICATION.md`) promises three things that were not
backed by code: a self-hosted verified backend, "runs on any hardware", and machine-checked
contracts. It also left the safety story implicit — different documents claimed Rust-style
ownership, C++-style `NuxSafe` wrappers, and Rattle-style contracts without saying which one
is normative for a flight build.

This document makes the safety story explicit and gives each promise a code path:

| Promise | Where it lives now |
|---|---|
| "Like C, straight on the metal" | `nux/compiler/nux_backend/baremetal.nux` |
| "Safer than Rust" | `nux/compiler/nux_check/rules.nux` (ownership already in `nux_borrow/borrowck.nux`) |
| "Rattle-style proof" | `nux/compiler/nux_verify/verify.nux` |
| "Survives broken hardware" | `lib/std/fault.nux`, `lib/std/blackbox.nux` |
| "Support exists" | `nux/compiler/nux_support/support.nux` + diagnostic codes |

The single normative rule: **a program is only "flight safe" if it declares a safety profile
and passes `nux check` for that profile and `nux verify` for its contracts.** Nothing else is
a guarantee.

---

## 2. Execution model: no engine, no VM, no interpreter

Nux has two build modes. They must not be confused with each other.

### 2.1 Hosted mode (unchanged)

`nux run main.nux` → bytecode (`.nuxi`/`.nxb`) → OVM interpreter → baseline JIT → optimised
native. This is the developer loop. It stays.

### 2.2 Direct-to-metal mode (new)

`nux build --target <target> --emit bin|elf|hex` produces machine code with **no runtime
engine**: no VM loop, no bytecode, no GC, no interpreter, no host OS.

```
.nux source
  -> nux_lex / nux_parse / nux_resolve / nux_typeck     front end
  -> nux_lower                                          typed MIR
  -> nux_verify                                         contracts discharged or build fails
  -> nux_check                                          profile rules enforced
  -> nux_backend::baremetal                             register allocation, codegen, layout
  -> image writer                                       ELF / raw bin / Intel hex
```

Properties that make this "like C but safer":

* **Freestanding floor.** The only thing linked is what the program imports. A bare program
  links to zero bytes of runtime; `std` functions are `@[builtin]` or pure Nux.
* **Explicit entry and vectors.** `@[entry]` marks the reset handler. `@[interrupt]` marks ISRs.
  The backend emits the vector table, `.text`/`.rodata`/`.data`/`.bss` sections and a startup
  stub that zeroes `.bss` and copies `.data` — the same job `crt0.S` does for C.
* **No hidden allocation.** If a program allocates, the allocation is visible at the call site
  and fails the build under profiles P2/P3 unless it is a `@[static_pool]` arena.
* **Deterministic codegen.** No tiered compilation, no profile-guided surprise, same source +
  same target + same compiler version = identical image. Images are content-addressed so a
  flight image can be checked byte-for-byte against a rebuilt one.

Image contract per target: `entry`, `load address`, `stack top`, `ram/flash size`, `vector
table offset`, `endianness`, `pointer width`. That is the whole porting surface for a new chip
and it lives in a `.nuxg` file, not in the compiler.

---

## 3. The four safety bars, as profiles

All four bars the project needs are kept — but each is a *profile*, selected per module, so
"easy" and "provable" are not forced on each other.

| Bar | Profile | Guarantees | Bans |
|---|---|---|---|
| Pragmatic (Rust-level) | `P0` | no use-after-move, no aliasing `&mut`, no data races, bounds checked, `Result`-only errors | raw deref outside `unsafe` |
| Deterministic flight | `P1` | P0 + no heap, no GC, bounded stack, bounded loops, no unbounded recursion | `Vec`, `String`, `alloc`, dynamic dispatch, `async` |
| MISRA-style strict | `P2` | P1 + rule set enforced statically, checked arithmetic only, no implicit narrowing, single return per function, no float `==` | bare `+ - * /`, `as` casts, `unsafe` without an id |
| Verifiable (SPARK-like) | `P3` | P2 + every public function has `requires`/`ensures`, no runtime bounds checks in trusted code, `#[total]` required | unproved obligations, `unsafe` at all |

Profiles compose downward: a P3 module is a legal dependency of a P1 module; a P0 module may
not be linked into a P3 binary.

Declared in `nux.toml`:

```toml
[profile]
name = "flight"
default = "P1"
strict = ["guidance/*"]
```

or per module: `@[profile(P1)]` on the module header.

---

## 4. Syntax: seven additions

Design rule for every addition: **the safe form is the short form, the dangerous form has to
be typed out.** That is what makes the language easier *and* harder to misuse.

### 4.1 Arithmetic says what happens on overflow

```
var a = x + y;      # checked: overflows are an error (build fails in P2/P3, fault in P0/P1)
var b = x +% y;     # wrapping, explicit, always allowed
var c = x +| y;     # saturating, the default in control loops
var d = x +? y;     # checked, returns Option[T] — use with ?
```

`+%`, `+|`, `+?` (and the same for `-`, `*`, `<<`) remove the "did the author think about
overflow?" question that MISRA rule 12.x exists to answer.

### 4.2 Contracts on every function

```
func at(data: &Vec[i32], n: usize) -> i32
    requires { n < data.len }
    ensures  { result == data.get(n) }
{
    return data.at(n);      # proven access, zero bounds-check cost
}
```

`requires` is an obligation on the caller, `ensures` a promise to it. `#[total]` states the
function terminates on all inputs and covers every case. `#[pure]` states no side effects —
required in P3 for anything called from a contract.

### 4.3 `unsafe` must say what it assumes

```
unsafe assumes "HW-014: GPIO base 0x40020000 is mapped for the life of the boot"
{
    var reg: *u32 = 0x40020000;
    *reg = 1;
}
```

Every `unsafe` block carries an id and a sentence. `nux check` fails a P2/P3 build on an
`unsafe` block without one, and `nux support` lists every unsafe id in the binary — that list
*is* the safety case appendix. This is the main improvement over Rust for certified work:
Rust makes you write `unsafe`, Nux makes you justify it, in the code, where the reviewer looks.

### 4.4 Indexing has three forms, none of them silent

```
var a = data[i];        # bounds-checked (P0/P1), proof obligation (P2/P3)
var b = data.at(i);     # proven: caller discharged i < len; no runtime check
var c = data.get(i);    # Option[T], never traps
```

### 4.5 Attributes that reach codegen and the checker

```
@[entry]                     # reset handler / program entry
@[interrupt(name = "TIM2")]  # ISR, gets the right prologue/epilogue
@[no_std]                    # no hosted runtime, freestanding only
@[deterministic]             # no heap, no unbounded loop, fixed stack
@[stack(512)]                # per-function stack budget, checked against the call graph
@[wcet(max_us = 40)]         # budgeted worst-case execution time, reported by `nux wcet`
@[tmr]                       # state replicated 3x, majority-voted on read
@[scrub(interval_ms = 1000)]# background memory scrub, corrects single-bit upsets
@[static_pool(1024)]         # the only legal heap in P1-P3: fixed arena
@[trusted]                   # audited FFI boundary; requires an unsafe id
```

### 4.6 Faults are a first-class control construct

```
on fault {
    FaultKind.Watchdog      => { enter_safe_state(); },
    FaultKind.MemoryParity  => { recover_from_tmr(); },
    FaultKind.Brownout      => { persist_state(); hw::halt_forever(); },
    _                       => { enter_safe_state(); }
}

safe_state {
    actuators_zero();
    radio_transmit_beacon();
    while (true) { watchdog_kick(); }
}
```

A fault is not an exception: it cannot be ignored, it is ordered, and the fall-through is
`safe_state`, which the checker requires to be `#[total]` and to contain no allocation.

### 4.7 Units are checked, not commented

```
@[unit("m/s")]
type Velocity = f32;

var v: Velocity = 3.0;        # fine
var t: f32<Celsius> = v;      # build error: m/s is not Celsius
```

Unit checking lives in `nux_typeck` as a refinement layer over `f32`/`f64`; it costs nothing
at runtime because it is erased after type checking. This kills the largest single class of
spacecraft software bug — a units mismatch that typechecks in C.

---

## 5. Fault-tolerant runtime libraries (new)

Everything here is pure Nux, no allocation, no engine, and usable from P1 upward.

| Module | Purpose |
|---|---|
| `std/checked` | checked / saturating / wrapping arithmetic, `NonZero`, unit-tagged quantities, fixed-point |
| `std/validate` | range, rate-of-change, plausibility and cross-channel voting validators for sensor input |
| `std/bounded` | `StaticVec[T, N]`, `RingBuffer[T, N]`, `FixedMap[K, V, N]` — the whole container set with no heap |
| `std/contracts` | runtime-checkable `requires`/`ensures`/`assumes` helpers for P0/P1, compiled out in P3 |
| `std/fault` | fault kinds, containment, TMR voting, watchdog policy, safe-state machine, brownout-safe state store, memory scrubbing |
| `std/blackbox` | CRC-protected event log in a persistent ring, survives reset, dumped by `nux support` |
| `std/hw` (extended) | MMIO read/write with read-back verification and parity checks |

Design constraints these libraries obey, enforced by `nux check`:

1. no `alloc`, no `Vec`, no `String` in their own bodies;
2. every public function either returns `Result`/`Option` or is `#[total]` and infallible;
3. no floating-point in `std/fault` (no NaN traps in a fault handler);
4. all buffers are caller-supplied or static — the library never owns memory.

---

## 6. Support system

"Support" here means three concrete things, all offline, no telemetry.

### 6.1 Diagnostic codes

Every `nux check` finding carries a stable code, so a reviewer, a CI gate and a support
engineer talk about the same thing:

| Range | Meaning |
|---|---|
| `NX01xx` | ownership / borrow violations |
| `NX02xx` | determinism (heap, unbounded loop, recursion, dispatch) |
| `NX03xx` | arithmetic (overflow, narrowing, float equality) |
| `NX04xx` | unsafe discipline (missing id, missing `assumes`, FFI not `@[trusted]`) |
| `NX05xx` | hardware (unaligned MMIO, missing volatile, write without read-back) |
| `NX06xx` | contracts / proof (unproved obligation, missing `#[total]`) |
| `NX07xx` | resource (stack budget, WCET budget, static pool exhausted) |

Each diagnostic carries a span, the rule id (e.g. `MISRA-12.2`), a help line and a fix-it.

### 6.2 `nux support bundle`

`nux support bundle -o bundle.nxsb` collects: compiler version and hash, target descriptor,
active profiles, full diagnostics, the unsafe-id inventory, the blackbox log, stack and WCET
reports. It is a single file a colleague can replay. Implementation:
`nux/compiler/nux_support/support.nux`.

### 6.3 Support gates in CI

`nux check --profile flight --deny warnings`, `nux verify --strict`, `nux wcet --report`.
A build that fails any gate is not releasable — that is the whole enforcement mechanism.

---

## 7. Porting to a new chip

One `.nuxg` file plus, at most, one driver library. Example (`nux/targets/riscv32-virt.nuxg`):

```
@hardware("riscv32-virt")
@target(arch = "riscv32", entry = 0x80000000, ram = 0x10000, flash = 0x400000)

register(0x10000000) as UART0_BASE
register(0x10000004) as UART0_TXDATA
```

The backend reads the descriptor; no compiler change is needed for a new board. This is the
"create and use as go" claim, made mechanical.

---

## 8. Validation: what has to be true before anyone trusts it

| Gate | Test |
|---|---|
| Native image boots | `nux/compiler/tests/ui/baremetal_blink.nux` builds for riscv32/armv6m and enters `main` |
| No engine linked | image symbol table contains no VM/JIT symbols; binary size ≈ code size |
| Rules catch bugs | `nux/compiler/tests/ui/check_rules_fail.nux` fails with the expected `NX02xx`/`NX03xx` codes |
| Contracts catch bugs | `nux/compiler/tests/ui/verify_fail.nux` reports the unproved goal by `file:line` |
| Fault handling works | fault injection harness forces each `FaultKind` and asserts `safe_state` is reached |
| Determinism | two builds of the same source produce identical bytes |
| Bounded resources | `nux wcet` and `@[stack]` reports stay inside declared budgets |

Fault injection is the one that matters most for the stated goal ("broken hardware"): a
`@[fault_inject]` build flips bits in TMR state, truncates sensor reads and stalls the
watchdog, and the test asserts the system reaches safe state instead of misbehaving.

---

## 9. What is implemented in this commit, and what is not

Honest status. Nothing below is claimed to be more than it is.

| Item | State |
|---|---|
| Safety profile model, diagnostic code ranges, rule catalogue | **implemented** (`nux_check/rules.nux`, `nux_check/checker.nux`) |
| Contract obligation generator + tactic engine (`auto`, `split`, `induct`, `grind`) | **implemented as a front end** — obligations are generated and reported; the solver is conservative and will leave hard goals unproved rather than claim success |
| Bare-metal target descriptors, section/vector-table/startup emission, image writer | **implemented as a descriptor + layout model**; instruction selection for each arch is the next slice |
| Lexer/parser support for `assumes`, profile and safety attributes, overflow operators | **implemented** |
| `std/checked`, `std/validate`, `std/bounded`, `std/fault`, `std/blackbox`, `std/contracts` | **implemented in pure Nux** |
| `nux support bundle` | **implemented** (collects what the toolchain already knows) |
| Full self-hosted verified backend (spec §19) | **not implemented** — this is the multi-year item, not a commit |
| WCET analysis, unit refinement in `nux_typeck`, per-arch instruction selection | **designed, not implemented** |

The gap between §19 of the spec and this table is the real roadmap. Everything claimed as
implemented here is either in this repository's source or clearly marked as a front end.

### Addendum: the pure-Nux standard library and the bootstrap

A second gap sat underneath the first: eleven modules in `lib/std` called builtins
implemented by the Rust and C parts of the tree, so the toolchain could not be rebuilt
from its own source. That is addressed by:

| Item | State |
|---|---|
| `lib/nuxstd` — Option, Result, syscalls, allocator, formatting, strings, `Vec`, buffered I/O, panic path, test harness, SHA-256, arena, bitmaps, sorting, integer maths, time, files, logging | **implemented in pure Nux**; only `core/sys` touches the machine (four hooks) |
| `nux self verify / build / test / hash / diff` — seed pinning, stage1, stage2, fixed-point comparison | **implemented** |
| stage1 compiler pipeline in Nux (`nux_self/compiler.nux`) wiring every pass | **implemented** |
| front end (lexer, parser, AST), resolver, type checker, borrow checker, MIR lowering | **implemented** |
| instruction selection covering every MIR op the front end emits, both targets | **implemented**; asserted by `nux/compiler/tests/codegen_test.nux` |
| seed binary pinned by hash in `bootstrap/stage0.lock` | **not yet** — recorded as `PENDING`, and `nux self verify` fails loudly until it is real |
| fixed point demonstrated end to end on hardware | **not yet** — needs the pinned seed and a complete front end |

`lib/std` stays for compatibility; new code uses `nuxstd`. See `bootstrap/README.md` for
the chain, the trust argument around the seed, and what is honestly missing.

---

## 10. Roadmap

1. **Phase 1 (this commit)** — profiles, rules, contract front end, bare-metal layout,
   fault-tolerant stdlib, support bundle.
2. **Phase 2** — riscv32 + armv6m instruction selection and real image output; boot on QEMU
   and on one physical board; differential test against an equivalent C program.
3. **Phase 3** — WCET and stack analysis; fault injection harness; unit refinement in typeck.
4. **Phase 4** — proof backend that discharges the obligations this front end generates
   (bounds, no-overflow, termination), so P3 code carries no runtime checks.
5. **Phase 5** — self-hosting: the compiler builds itself in direct-to-metal mode, and the
   kernel of the checker verifies itself.
