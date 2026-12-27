# Example Programs

All examples run as-is in the playground (`playground/index.html`) or locally with `nux run examples/<file>`.

| File | Teaches | Concepts |
| --- | --- | --- |
| `hello.nux` | first program | `fn`, `print`, return codes |
| `fizzbuzz.nux` | control flow | `while`, `if`/`else if`, `mod` |
| `fibonacci.nux` | recursion | parameters, two-branch recursion |
| `checked_math.nux` | value safety | checked arithmetic, deterministic traps on `/ 0` and overflow |
| `result.nux` | error handling | no exceptions, `Result<T, E>`, `Ok`/`Err`, `match` |
| `primes.nux` | arrays + loops | array literal `[v; n]`, indexing, bounds checking, nested `while` |

Every program is deterministic: same source, same output, same step count. The engine (`lib/lang/engine.nux`) enforces this — `checked_math.nux` traps on `10 / 0` exactly like a native build, and `result.nux` shows the uniform error path (`Err` never panics).

## Running locally

```
nux run examples/hello.nux                    # interpret
nux run --emit=wasm examples/fibonacci.nux    # compile to wasm32
nux run --emit=asm examples/primes.nux --target=riscv32
```

## Contributing examples

Keep each example: under 30 lines, single concept, deterministic output, named after what it teaches.
