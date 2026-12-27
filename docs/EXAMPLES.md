# Nux Example Programs

Every example below runs in three places with identical output:

- the [Playground](playground.html) (GitHub Pages, browser-only)
- the CLI: `nux run examples/<name>.nux`
- the REPL: paste into `nux repl`

They are ordered easiest-first; see [LEARNING_PATH.md](LEARNING_PATH.md)
for the full curriculum. All output is deterministic — same source, same
result, every machine.

---

## 1. hello.nux — your first program

```nux
# hello.nux
fn main() {
    print(1 + 2);        # arithmetic
    let x = 10 * 10 + 1;
    print(x);            # 101
    print(100 / 4);      # 25
    print(101 % 10);     # 1
}
```

**Output:** `3`, `101`, `25`, `1`

Covers: `fn`, `let`, `print`, `#` comments, the five arithmetic operators.

---

## 2. countdown.nux — while loops

```nux
# countdown.nux
fn main() {
    let n = 5;
    while (n > 0) {
        print(n);
        let n = n - 1;
    }
    print("liftoff");    # literal string echo
}
```

**Output:** `5 4 3 2 1 liftoff` (one per line)

Covers: `while`, comparison `>`, updating a binding.

---

## 3. fizzbuzz.nux — if / else chains

```nux
# fizzbuzz.nux
fn main() {
    let i = 1;
    while (i <= 15) {
        if (i % 15 == 0) {
            print(1515);       # FizzBuzz
        } else {
            if (i % 3 == 0) {
                print(3);      # Fizz
            } else {
                if (i % 5 == 0) {
                    print(5);  # Buzz
                } else {
                    print(i);
                }
            }
        }
        let i = i + 1;
    }
}
```

Covers: `if`/`else` nesting, `%`, `==`, `<=`.

---

## 4. collatz.nux — loops with a data property

```nux
# collatz.nux — steps for n = 27
fn main() {
    let n = 27;
    let steps = 0;
    while (n != 1) {
        if (n % 2 == 0) {
            let n = n / 2;
        } else {
            let n = 3 * n + 1;
        }
        let steps = steps + 1;
    }
    print(steps);   # 111
}
```

**Output:** `111`

Covers: stateful iteration. Because division is truncating and there are
no exceptions, this program is fully deterministic.

---

## 5. primes.nux — helper functions

```nux
# primes.nux — trial division
fn is_divisible(n, d) {
    return n % d;
}
fn main() {
    let n = 2;
    while (n < 50) {
        let d = 2;
        let prime = 1;
        while (d * d <= n) {
            if (is_divisible(n, d) == 0) {
                let prime = 0;
            }
            let d = d + 1;
        }
        if (prime == 1) {
            print(n);
        }
        let n = n + 1;
    }
}
```

**Output:** `2 3 5 7 11 13 17 19 23 29 31 37 41 43 47`

Covers: user-defined functions, parameters, early `return`, nested loops.

---

## 6. fib.nux — recursion

```nux
# fib.nux
fn fib(n) {
    if (n <= 1) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}
fn main() {
    let i = 0;
    while (i < 15) {
        print(fib(i));
        let i = i + 1;
    }
}
```

**Output:** `0 1 1 2 3 5 8 13 21 34 55 89 144 233 377`

Covers: recursion, base cases, multiple `return` paths. The engine's
step budget catches runaway recursion instead of crashing.

---

## 7. gcd.nux — early return with Result-style thinking

```nux
# gcd.nux — Euclid's algorithm
fn gcd(a, b) {
    while (b != 0) {
        let t = b;
        let b = a % b;
        let a = t;
    }
    return a;
}
fn main() {
    print(gcd(48, 18));    # 6
    print(gcd(101, 13));   # 1
    print(gcd(270, 192));  # 6
}
```

Covers: the classic imperative loop-and-swap idiom.

---

## 8. overflow.nux — checked arithmetic, no surprises

```nux
# overflow.nux — Nux traps overflow instead of wrapping silently
fn main() {
    let big = 9223372036854775807;   # i64 max
    let r = big + 1;                 # trap: overflow: add (dev profile)
    print(r);                        # never reached in trap mode
}
```

Run with the release profile to allow wrapping instead:
`nux run --profile release examples/overflow.nux`

Covers: the safety model — errors are values and traps, never silent
corruption. Mirrors `checked_add` in `lib/lang/engine.nux`.

---

## 9. savings.nux — deterministic domain logic

```nux
# savings.nux — compound savings with basis points (no floats)
fn compound(principal, annual_bp, years) {
    let mut_total = principal;
    let y = 0;
    while (y < years) {
        let interest = mut_total * annual_bp / 10000;   # bp = 1e-4
        let mut_total = mut_total + interest;
        let y = y + 1;
    }
    return mut_total;
}
fn main() {
    print(compound(10000, 500, 10));   # 10000 at 5.00% for 10y
}
```

**Output:** `16288` (truncated micro-denominated integer)

Covers: the fixed-point convention (`micro = 1e-6`, `bp = 1e-4`) that
replaces floating point across the standard library.

---

## 10. stats.nux — the numeric core

```nux
# stats.nux — sum and max over a fixed series
fn max2(a, b) {
    if (a > b) { return a; }
    return b;
}
fn main() {
    let n = 10;
    let i = 1;
    let total = 0;
    let biggest = 0;
    while (i <= n) {
        let v = i * i;              # 1, 4, 9, ... 100
        let total = total + v;
        let biggest = max2(biggest, v);
        let i = i + 1;
    }
    print(total);      # 385
    print(biggest);    # 100
}
```

**Output:** `385`, `100`

Covers: composing helpers with loops — the standard pattern for the
arrays/slices lessons in the learning path.
