# Nux benchmarks

Micro-benchmarks for the capability modules, written to be run and recorded,
not to be claimed. Every harness is deterministic: the workload comes from a
Lehmer RNG (state = state * 48271 mod 2147483647) with a fixed seed, so the
same file produces the same operation sequence on every run and every target.
Only the tick counts differ, because only the machine differs.

## Running

```sh
nux run benchmarks/bench_tape.nux
nux run benchmarks/bench_tasks.nux
nux run benchmarks/bench_model.nux
nux run benchmarks/bench_own.nux
nux run benchmarks/bench_os.nux
nux run benchmarks/bench_gfx.nux
nux run benchmarks/bench_hash.nux
nux run benchmarks/bench_sort.nux
nux run benchmarks/bench_ring.nux
nux run benchmarks/bench_heap.nux
nux run benchmarks/bench_utf8.nux
nux run benchmarks/bench_diff.nux
```

Each harness prints one line per phase: elapsed ticks, and for the tape
harness ticks-per-1000-operations (`tk/kop`). Tick source is the CPU
timestamp counter (`std::hw` `rdtsc`). It is a 32-bit counter and wraps
about every 1.4 seconds on a 3 GHz part; the harnesses here finish well
inside that window, and a longer benchmark should diff the counter with
wrapping subtraction (`-%`), which is how `std::hw` itself does it.

## What each file measures

| File | Module | Phases |
| --- | --- | --- |
| `bench_tape.nux` | `std::tape` | put, read, seek+peek, mark+rewind over a 50,000-byte buffer |
| `bench_tasks.nux` | `std::tasks` | spawn+wait_all (2,000 tasks), 64 tasks x 64 step(1), 500 races, 500 timeouts |
| `bench_model.nux` | `verify::model` | graph build (4,000 states, ring + 3 chords each), clean check, counterexample check, bound-limited check |
| `bench_own.nux` | `lang::own` | full ownership check of a 20,000-instruction legal stream, a violating stream, and a 1,000-deep scope nest |
| `bench_os.nux` | `os::win` `os::linux` `os::mac` `os::other` | registry set/get pairs over rotating names (20,000), poller inject/wait across eight fds (20,000), plist encode/decode round trips (2,000), handle alloc/dup/close/close windows (20,000) |
| `bench_gfx.nux` | `gfx::canvas` | canvas clears (2,000), random lines (500), random circle strokes (200), text lines (300), random puts with a flush every 500 (5,000) |
| `bench_hash.nux` | `std::hash` | fresh-key inserts including the rebuild ladder (20,000), lookups over present keys (20,000), colliding half-insert half-lookup mix (20,000), the grow-from-nothing climb (50,000) |
| `bench_sort.nux` | `std::sort` | random 20,000-element sort, already-sorted sort, reverse-sorted sort, binary_search + lower_bound ops over a sorted vector (20,000 each) |
| `bench_ring.nux` | `std::ring` | one-in-one-out push/pop cycles through the wrap (50,000), fill-to-full/drain-to-empty windows (2,500 windows of 8+8), pushes against a full ring (50,000 refusals) |
| `bench_heap.nux` | `std::heap` | interleaved push/pop pairs (20,000), heapify build from shuffled values (20,000), the sorted drain over a heapified 20,000 |
| `bench_utf8.nux` | `std::utf8` | encode a Lehmer-spread codepoint stream (20,000), decode_all over a pre-built mixed-width stream (20,000 codepoints), the validating scan over the same stream |
| `bench_diff.nux` | `text::diff` | byte-level edit_distance over a fixed 64x64 pair (1,000 calls), diff_lines over a fixed generated 60x60-line pair (500 rounds), diff_render over the pre-built diff (500 rounds) |

## Recording results

Fill the table below from an actual run and commit it with the machine
named. A number in this file without a machine name next to it is wrong by
definition.

| Date | Machine | File | Phase | Ticks | Notes |
| --- | --- | --- | --- | --- | --- |
| — | — | — | — | — | — |

## Scope

These twelve harnesses cover the modules that are written in Nux syntax and
therefore actually run. Modules still written in Rust syntax get benches
when they are ported — benching a module the compiler cannot read would be
a claim, not a measurement. `bench_os.nux` measures the OS resource models
from `lib/os/` and the generic handle table; every one of those modules
runs an unmeasured correctness pass before its measured pass, so a broken
module reports `bad=` next to its tick count instead of reporting a
number alone. `bench_utf8.nux` measures the strict UTF-8 boundary as it
leaves the Rust-syntax quarantine: the scan allocates nothing beyond the
output vectors the caller already owns. `bench_diff.nux` measures the
edit distance and the line diff the same way: the rolling two-row table
allocates once per call, and the diff walk allocates only its output.

## The resource budget

The language's constraint is a footprint under 2% of the smallest target it
ships for; `docs/FOOTPRINT.md` tracks that at the compiler level. These
harnesses exist so the library layer can be held to the same discipline:
the modules under measurement preallocate everything at construction
(`std::tape` capacity, `std::tasks` task list, `verify::model` visited
sets) and none of them allocate during a measured phase.
