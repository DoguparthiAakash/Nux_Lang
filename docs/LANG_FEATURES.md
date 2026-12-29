# Language features: control flow, type checking, O2 optimization

Three front-end capabilities shipped as importable modules in `lib/lang/`.
They plug into the existing pipeline without touching it:

```
source ──> lang.parse ──> lang.control ──> lang.types ──> lang.compile ──> lang.optimize ──> lang.engine
           expressions    statements      kinds           IR + O1           O2 passes          execution
```

## lang.control — if / else, while, break, continue

`lib/lang/control.nux` extends the statement grammar `lang.parse` accepts.
`let`, assignment and `return` still delegate to the expression-core
parser; the control constructs lower to the BR / JMP / LABEL opcodes the
IR already had:

```nux
fn sum_to(n) {
    let s = 0;
    while (n > 0) {
        s = s + n;
        n = n - 1;
    }
    return s;
}
```

Lowering layout, labels allocated deterministically from 0:

| Construct | IR shape |
| --- | --- |
| `if (c) { T }` | `<c>`; `BR c -> L_then`; `JMP L_end`; `L_then:`; `<T>`; `L_end:` |
| `if (c) { T } else { E }` | `<c>`; `BR c -> L_then`; `<E>`; `JMP L_end`; `L_then:`; `<T>`; `L_end:` |
| `else if` chains | the else arm is another if-lowering, recursively |
| `while (c) { B }` | `L_top:`; `<c>`; `BR c -> L_body`; `JMP L_end`; `L_body:`; `<B>`; `JMP L_top`; `L_end:` |
| `break;` | `JMP L_end` of the innermost enclosing loop |
| `continue;` | `JMP L_top` of the innermost enclosing loop |

`break` / `continue` outside a loop are compile errors, not run-time ones.
The keywords are re-tagged onto `lang.parse`'s token stream in one sweep,
so `if`, `else`, `while`, `break`, `continue` are reserved words without
any change to the shared lexer. Entry point: `parse_control_fn(src)`
returns the `IRFunc` plus counters (`n_if`, `n_while`, `n_break`,
`n_continue`, `n_labels`).

The self-tests execute every lowered function through `lang.engine` and
assert the observed return values (`sum_to(5) == 15`, break/continue
behaviour, nested-loop binding), so the lowering matches the machine's
actual branch semantics: a `BR` reads its condition from `dst` and jumps
to `a` when the condition is non-zero.

## lang.types — static type checking

`lib/lang/types.nux` checks the expression core before lowering. Kinds
are the small integers the IR uses for opcodes: `0 int`, `1 bool`,
`2 str`, `3 unit`. Expressions are parsed against a declared
environment:

```nux
let mut env = env_new();
env_add_var(&mut env, "n", TY_INT);
env_add_var(&mut env, "flag", TY_BOOL);
env_add_fn(&mut env, "add", vec_of(TY_INT, TY_INT), TY_INT);

kind_of_source("add(double(n), n % 10)", &env)   # -> Ok(TY_INT)
kind_of_source("greeting + n", &env)             # -> Err("cannot apply + to str and int")
```

Operator contract, enforced bottom-up:

| Operators | Operand rule | Result |
| --- | --- | --- |
| `+` | `int + int`, or `str + str` (concatenation) | `int` / `str` |
| `- * / %` | `int` and `int` | `int` |
| `< <= > >=` | `int` and `int` | `bool` |
| `== !=` | equal kinds, any kind | `bool` |
| `&& \|\|` | `bool` and `bool` | `bool` |
| unary `-` | `int` | `int` |
| unary `!` | `bool` | `bool` |
| `if (c) { a } else { b }` | `c: bool`, branches equal | branch kind |

Errors name the exact spot: `undeclared variable: x`,
`call add wants 2 args, got 1`, `arg 2 of add: expected int, found bool`,
`branches of if differ: int vs str`. Precedence is `|| < && < == != <
<= > >= < + - < * / % < unary`, left-associative throughout, and the
checker is deterministic: same source plus same environment always gives
the same kind or the same error string.

## lang.optimize — the O2 passes

`lib/lang/optimize.nux` adds the value passes on top of `lang.compile`'s
O1 work (constant folding, dead blocks). Each pass is one deterministic
forward sweep; `optimize_fn` runs the value passes to a bounded fixpoint,
then the control passes once:

| Pass | Rewrites | Example |
| --- | --- | --- |
| algebraic | identities that hold for every input | `x + 0 -> COPY x`, `x * 0 -> 0`, `x % 1 -> 0` (safe for `x = 0`), `x - x -> 0`, `x == x -> 1` |
| strength reduction | `x * 2^k` with `k` in 1..62 | `x * 8 -> SHL x, 3` — bit-exact in wrap mode; `x / x -> 1` and `x % x -> 0` are **not** applied (0/0 traps) |
| copy propagation | reads of a copied register use the source | `COPY v2,v1; ADD v3,v2,3` -> `ADD v3,v1,3`; reaches `BR` conditions and `RET` values |
| branch threading | jump-to-jump chains collapsed | `JMP L1; L1: JMP L2` -> `JMP L2` |
| redundant jump | jump whose target is the next instruction | `JMP L; L:` -> removed |
| dead blocks | compile's orphan-label sweep, run last | untargeted labels removed |

Every rewrite must not change what the engine observes. The self-tests
prove it mechanically: each test builds one function, keeps an original
copy, optimizes the other, and executes both through `lang.engine` with
several argument values — including negatives, zero (the x/0 trap edge)
and a real loop — requiring identical values. Optimizing an already
optimized function rewrites nothing (fixpoint), and two optimizations of
the same input produce identical IR.

## Linking

`lang.control` links against `lang.parse` (lexer, `Parser`, expression
parser) and `lang.compile` (opcodes); `lang.optimize` links against
`lang.compile` and `lang.engine`; `lang.types` is fully self-contained.
Link order follows `docs/IMPORTS.md`: dependencies first, so for a
program importing all three the order is parse/compile/engine, then
control/types/optimize.

An executable tour of the syntax lives in `examples/control_flow.nux`.
