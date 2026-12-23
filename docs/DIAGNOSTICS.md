# Diagnostics Reference

Every diagnostic in Nux carries a stable code. The code is the contract: it goes in CI
output, in a support bundle, in a bug report and in a safety case, and it never changes
meaning once it is published.

`nux support explain NX0301` prints the same text this document does, offline.

Ranges:

| Range | Stage | Meaning |
|---|---|---|
| `NX00xx` | internal | the compiler itself failed a consistency check |
| `NX01xx` | lex, parse, resolve, borrow | source is malformed, or a name or ownership rule is broken |
| `NX02xx` | check | the safety profile forbids this construct |
| `NX03xx` | check, typeck | arithmetic or units are not stated precisely enough |
| `NX04xx` | check | unsafe code is not justified |
| `NX05xx` | check | hardware access is not safe |
| `NX06xx` | check, verify | a contract is missing, false, or unproved |
| `NX07xx` | analysis | a resource budget is exceeded |
| `NX08xx` | lint | not an error: a program that works and is harder to maintain than it needs to be |
| `NX11xx`–`NX15xx` | parse, resolve, link | structural problems: syntax, names, modules, symbols |

---

## Internal (`NX00xx`)

These mean the compiler made a mistake, not the program. Report them.

| Code | Meaning | What to do |
|---|---|---|
| `NX0001` | lexer made no progress | report: the scanner is stuck on an input it cannot classify |
| `NX0002` | unterminated block comment | close the `*/` |
| `NX0003` | integer literal too large | use a smaller literal, or a wider type with an explicit suffix |
| `NX0004` | expected digits after a base prefix | `0x` must be followed by hex digits |
| `NX0005` | unknown numeric suffix | use `u8`…`u64`, `i8`…`i64`, `f32`, `f64`, `usize`, `isize` |
| `NX0006` | unterminated string literal | close the quote; a missing quote at end of line is reported here |
| `NX0007` | unterminated character literal | a `'` needs its closing `'` |
| `NX0008` | unexpected character | this byte is not part of the language |
| `NX0009` | invalid MIR | report: lowering produced a structurally broken function |

## Syntax and names (`NX01xx`, `NX11xx`)

| Code | Meaning | Example that triggers it |
|---|---|---|
| `NX0100` | expected a token, found another | `func f( { }` — the parser says which token it wanted |
| `NX0101` | use of a moved value | `var b = a; print(a);` |
| `NX0102` | aliasing borrow | `var r = &mut x; var s = &x;` |
| `NX0103` | returning a borrow of a local | `return &local;` |
| `NX0104` | shared state across threads | a `!Sync` value passed to a second thread |
| `NX0110` | unsupported declaration at module scope | a statement where a declaration belongs |
| `NX0111` | duplicate declaration | two `func process()` in one module |
| `NX0112` | unresolved name | a typo, or a missing `import` |
| `NX0120` | function can fall off the end | `func f() -> i32 { if (x) { return 1; } }` |
| `NX0121` | returning a value from a void function | `func f() { return 1; }` |
| `NX0122` | condition is not `bool` | `if (count)` — write `if (count > 0)` |
| `NX0123` | index is not an integer | `data["x"]` |
| `NX0124` | type cannot be indexed | indexing an `i32` |
| `NX0125` | cast not allowed | `Point as i32` — there is no reinterpretation in this language |
| `NX0126` | `?` on a non-`Result` | `var x = 5?;` |
| `NX0127` | unknown type in a struct literal | `Typo { x: 1 }` |
| `NX0128` | no such field | `Point { z: 1 }` |
| `NX0129` | logical operator on non-bools | `a && 3` |
| `NX0130` | comparing incompatible types | `x < "hello"` |
| `NX0131` | bitwise operator on non-integers | `1.5 & 2` |
| `NX0132` | arithmetic on non-numbers | `"a" - "b"` |
| `NX0133` | `!` on a non-bool | `!5` |
| `NX0134` | unary `-` on a non-number | `-"x"` |
| `NX0135` | dereferencing a non-pointer | `*x` where `x: i32` |
| `NX0136` | wrong argument count | `f(1, 2)` where `f` takes one |
| `NX0137` | type mismatch | assignment, argument, return or field — the message names which |
| `NX0140` | import cycle | `a` imports `b` imports `a` |
| `NX0141` | module file unreadable | a path in the build list that does not exist |
| `NX0142` | import does not resolve | `import "core/nosuchmodule"` |

## Determinism (`NX02xx`)

These are the rules a flight profile adds. Each one exists because the construct makes a
resource unbounded or the timing unprovable.

| Code | Meaning | Fix |
|---|---|---|
| `NX0201` | heap allocation in a no-heap profile | use `std/bounded`, or a `@[static_pool]` arena |
| `NX0202` | loop with no provable bound | iterate a bounded container, or add a decreasing variant |
| `NX0203` | recursion | rewrite iteratively — recursion makes stack depth unbounded |
| `NX0204` | dynamic dispatch | use a generic parameter (monomorphised) or an explicit match |
| `NX0205` | `async` in a flight profile | use a fixed-rate loop with `@[wcet]` |
| `NX0206` | floating point in a strict profile | use `Fix16`/`Fix32` from `std/checked` |

## Arithmetic and units (`NX03xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0301` | overflow behaviour not stated | write `+%`, `+\|` or `+?` |
| `NX0302` | narrowing cast may truncate | `narrow_checked`, which returns `Option` |
| `NX0303` | floating point compared for equality | `approx_eq` |
| `NX0304` | divisor not proven non-zero | take a `NonZero[T]`, or use `checked_div` |
| `NX0305` | signed and unsigned mixed | make both operands the same signedness at the boundary |
| `NX0306` | dimension mismatch in addition | the message names both dimensions |
| `NX0307` | dimension mismatch in comparison | compare like with like, or convert explicitly |
| `NX0308` | dimension mismatch in assignment | convert with `.convert(target)` |

`NX0306`–`NX0308` are the Mars Climate Orbiter family. A pound-force second assigned to a
newton second is rejected, and the fix is an explicit conversion, not a cast.

## Unsafe discipline (`NX04xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0401` | unsafe block carries no assumption | `unsafe assumes "HW-014: why this is safe" { … }` |
| `NX0402` | assumption has no audit id, or a duplicate id | one id per claim, `ID: sentence` |
| `NX0403` | foreign function not audited | mark `@[trusted]` after review, or wrap it |
| `NX0404` | raw pointer dereferenced in safe code | wrap it in `unsafe` with an assumption |

The id is the point. `nux support unsafe-report` lists every assumption in a binary, and
that list is the appendix a reviewer reads.

## Hardware (`NX05xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0501` | MMIO access not naturally aligned | use the accessor whose width matches the register |
| `NX0502` | register write not verified | `std/hw::write_verify`, which reads back |
| `NX0503` | device accessed through a non-volatile pointer | use the `std/hw` accessors |

## Lint (`NX08xx`)

Findings here never fail a build unless the caller asks. Each is a program that works.

| Code | Finding | Fix |
|---|---|---|
| `NX0801` | parameter is never read | remove it, or use it — usually a signature that changed and a call site that did not |
| `NX0802` | block has no instructions | a note, not a warning: a join block is legitimate |
| `NX0803` | function over the instruction budget | split it; a function nobody can hold in their head cannot be reviewed |
| `NX0804` | block is unreachable | remove it, or fix the branch that was supposed to reach it |
| `NX0805` | literal repeated four or more times | name it; the day somebody changes one of them is the day the driver breaks |
| `NX0806` | match omits enum members and has no wildcard | add the missing arms, or a `_` arm if the default is deliberate |

`NX0806` is the one that makes an enum worth having. In C the equivalent is a `switch` with a `default:` that silently
swallows the case somebody added last week; here the omission is reported at the match, which is where it will be fixed.

## Contracts and proof (`NX06xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0601` | obligation unproved (or false) | strengthen the callee's `requires`, or prove it with a tactic |
| `NX0602` | public function has no contract | add `requires { }` and `ensures { }` |
| `NX0603` | public function is not `#[total]` | prove termination and coverage, then mark it |
| `NX0604` | contract calls an impure function | mark the helper `#[pure]` |

`NX0601` distinguishes *false* from *unproved*. A false contract is a bug in the program; an
unproved one may be a limitation of the tactic set. The verifier never reports one as the
other, because a verifier that guesses is worse than no verifier.

## Resources (`NX07xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0701` | stack budget exceeded | shrink locals, or raise `@[stack(n)]` with a justification |
| `NX0702` | static pool exhausted | raise `@[static_pool(n)]`, or shrink the allocation |
| `NX0703` | WCET budget exceeded | shorten the loop, or raise `@[wcet(max_us)]` |

## Symbols and linking (`NX15xx`)

| Code | Meaning | Fix |
|---|---|---|
| `NX0150` | no definition of the entry point | mark the entry function `@[entry]` and name it `main` |
| `NX0151` | duplicate symbol definitions | two modules define the same name; rename one |
| `NX0152` | relocation outside its section | report: this is a compiler bug |
| `NX0153` | undefined symbol | the module that needs it is named; add the definition or the import |

---

## Reading a diagnostic

```
error[NX0301]: overflow behaviour of '+' is not stated
  --> src/control.nux:42:16
   |
42 |     var error = target - current;
   |                       ^ here
   = help: write -% (wrapping), -| (saturating) or -? (checked)
```

Four parts, and each one is there for a reason:

1. **code** — stable, citable, greppable, and the same offline and online;
2. **location** — file, line, column of the expression, not of the function;
3. **the line itself** — so the fix does not require opening an editor to understand;
4. **help** — the construct to write instead, phrased as a replacement rather than advice.

A diagnostic without a help line is a diagnostic that will be searched for, and a
diagnostic without a location is one that will be ignored.
