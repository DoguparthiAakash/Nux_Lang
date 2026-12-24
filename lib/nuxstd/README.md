# nuxstd — the standard library, written in Nux

Everything in this directory is ordinary Nux source. It compiles with the same
front end, the same MIR and the same code generator as your own program, and it
carries no dependency on the C or Rust runtime that the older `lib/std` modules
leaned on.

## The rule

**No module here may use a compiler builtin except `core/sys`.** That is the whole
of the discipline: one file is allowed to touch the machine, and everything above
it is portable Nux. `nux check --profile P1` enforces the rest — no heap, no
unbounded loops, no unjustified `unsafe`.

If a new module needs a builtin, that is a design problem to solve in `core/sys`,
not a builtin to add.

## The irreducible surface

`core/sys` is the bottom of the stack. What it needs from the machine is small, and
worth listing exactly, because "we wrote it in Nux" is only honest if you can see
where the Nux stops:

| Need | Why it cannot be written in Nux | Hosted | Bare metal |
|---|---|---|---|
| `syscall` instruction | it *is* the instruction | `nux_syscall` | — |
| console byte out | writes a device register | — | `nux_console_write` |
| halt | stops the core | — | `nux_baremetal_halt` |
| monotonic ticks | reads a counter register | `clock_gettime` | `nux_baremetal_ticks_ns` |

Four hooks. Everything else — the allocator, the formatter, the string type, the
buffers, the test harness — is Nux.

Two more builtins appear in the layer above, and both are pure compiler services
rather than runtime services: `str_from_raw` and `slice_from_raw` (constructing a
borrowed view over bytes the program already owns) and `sizeof_element[T]` (a
type query). No code runs for any of them.

## Layout

```
core/result.nux    Option and Result, defined here rather than by the runtime
core/sys.nux       syscalls, errno, brk, monotonic clock — the only hardware surface
core/mem.nux       first-fit allocator with coalescing, poisoning and accounting
core/fmt.nux       allocation-free formatting: integers, hex, binary, fixed point
core/string.nux    &str operations and an owned String, UTF-8 correct
core/vec.nux       growable array on the Nux heap
core/io.nux        buffered writer and line reader over raw syscalls
core/panic.nux     the fault path: no allocation, no formatter that can fail
core/test.nux      the test harness, so tests do not need another language
core/hash.nux      SHA-256, for pinning the seed and hashing images
core/arena.nux     bump allocator with checkpoint/rollback — per-file lifetimes
core/bitmap.nux    fixed bit sets, popcount, trailing zeros, de Bruijn table
core/sort.nux      stable insertion and merge sort, binary search, select
core/math.nux      integer maths, wide multiply-divide, Q16.16 trig
core/time.nux      monotonic instants, deadlines, rate limits, civil dates
core/fs.nux        files and paths, hosted only; fails cleanly on bare metal
core/log.nux       structured logging with a post-mortem ring, no allocation
core/bytes.nux     endian-exact reads and writes, bounds-checked cursors, varints
core/json.nux      JSON parser with a caller-supplied node array, and a writer
core/encoding.nux  hex, base64 and percent, both directions, into caller buffers
core/net.nux       TCP with deadlines, numeric IPv4 only, hosted only
core/ptr.nux       alignment, region checks, overlap-safe copy, checked size arithmetic
core/map.nux       open-addressed map over caller storage, tombstones, probe statistics
```

## Dependency order

```
result ──┬─> sys ──> mem ──> vec
         │            │
         ├─> fmt ─────┴─> string ──> io ──> test
         └─> panic

hash, arena, bitmap, sort, math, time, fs, log, bytes, json: leaf modules; they depend
only on result, except fs/time/log on sys and log on fmt and io
```

Nothing imports upwards. `core/sys` imports only `core/result`; `core/fmt` imports
only `core/result`. That ordering is what makes it possible to build the compiler
with a subset of the library when the full one does not fit.

## Why not just use `lib/std`?

`lib/std` is the earlier library: useful, but eleven of its modules call into
builtins implemented by the Rust and C parts of the tree. That is fine for a
hosted tool, and it is not fine for a language claiming to be self-sustaining — you
could not rebuild the toolchain from its own source.

`lib/std` stays for compatibility. New code should use `nuxstd`.

## Building it

```bash
nux check lib/nuxstd/core/*.nux --profile P0 --deny warnings
nux build lib/nuxstd/core/test.nux --target nux/targets/riscv32-virt.nuxg --emit elf
```

The library is also the first thing the bootstrap chain compiles: `nux self build`
builds nuxstd with the Nux compiler before it builds the compiler itself, so a
library regression breaks the bootstrap rather than being discovered later.

## What is deliberately absent

- **No garbage collector.** `String` and `Vec` have explicit `free`. A collector is
  a scheduling problem this language does not want to own.
- **No reference counting.** `Rc`/`Arc` are tempting and they hide cycles; if you
  need shared ownership, that is a design decision to make visibly.
- **No `printf`-style varargs.** Formatting is a Sink you write into; a variadic
  formatter cannot be checked and cannot be used without an allocation.
- **No floating-point formatting on bare metal.** `put_fixed` takes a scaled
  integer, which is what a target without an FPU actually has.
