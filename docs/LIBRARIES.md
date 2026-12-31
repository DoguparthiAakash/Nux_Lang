# Nux Libraries by Category

Every importable module in `lib/`, grouped by category. Import paths map to files: `"std.heap"` loads `lib/std/heap.nux`. See `docs/IMPORTS.md` for the import syntax itself.

## std — core data structures and platform basics

| Module | Contents |
| --- | --- |
| `std.ring` | fixed-capacity ring buffer, O(1) push/pop, zero allocation after init |
| `std.heap` | binary min-heap / priority queue, heapify construction, heapsort drain |
| `std.hash` | FNV-1a string hash + open-addressing hash map (linear probing, auto-grow) |
| `std.sort` | insertion sort, median-of-three quicksort, binary search, lower bound |
| `std.utf8` | strict UTF-8 decode/encode: per-codepoint scan, overlong/surrogate rejection, byte-to-codepoint mapping |
| `std.log` | leveled logger (TRACE..ERROR, OFF) with a fixed-capacity ring sink, drop accounting, per-level counters |
| `std.tasks` | structured concurrency on a deterministic scheduler: spawn/join, race with a documented tie rule, timeouts, cancellation, pending() == 0 scope guarantee |
| `std.time` | injected monotonic clock, stopwatch with lap accounting, exact duration decomposition, timeout deadlines, integer benchmark helper |
| `std.tape` | preallocated byte cursor: put/read/peek, clamped seek/skip, mark/rewind, full-tape refusal - fixed capacity, O(1) cursor moves |
| `std.scaffold` | application blueprints: validate a build against the platform capability matrix, per-kind library composition, deterministic manifest text and project file tree |
| `std.math` | abs/min/max, pow, sqrt, gcd/lcm, bit tricks |
| `std.mem` | alloc/free/realloc, alignment, heap accounting |
| `std.string` | length, compare, concat, search, number conversion |
| `std.io` | VGA text output, print/println, hex/bin, panic |
| `std.hw` | port I/O, MMIO, PIC remap, rdtsc, halt |
| `std.fs`, `std.path`, `std.config`, `std.env` | filesystem paths, configuration, environment |
| `std.json`, `std.csv`, `std.encoding`, `std.compress`, `std.archive` | data formats |
| `std.crypto`, `std.crc` | hashing and integrity |
| `std.net`, `std.http`, `std.ws` | sockets, HTTP, websocket framing |
| `std.sched`, `std.scheduler`, `std.bus`, `std.sync`, `std.bounded` | concurrency and scheduling |
| `std.collections`, `std.checked`, `std.validate`, `std.contracts`, `std.fault` | safe collections and verification |
| `std.rand`, `std.test`, `std.testing`, `std.plot`, `std.gui` | randomness, testing, visualization |

## lang — the compiler and its toolchain

| Module | Contents |
| --- | --- |
| `lang.Modules` | the import system: parsing, resolution, link order, cycle detection |
| `lang.parse`, `lang.compile`, `lang.regalloc` | parser, IR lowering, register allocation |
| `lang.control` | structured control flow: if/else (else-if chains), while, break, continue lowered to BR/JMP/LABEL |
| `lang.types` | static type checker for the expression core: bottom-up kind inference, operator contract, exact error strings |
| `lang.eval` | tree-walking evaluator for the expression core: checked arithmetic, short-circuit logic, user functions with bounded recursion |
| `lang.optimize` | O2 passes: algebraic identities, strength reduction, copy propagation, branch threading |
| `lang.own` | the ownership and borrow checker as a library: init/copy/move/use/borrow/drop over scoped variables, counted shared borrows, exclusive mutable borrows, nine exact error strings |
| `lang.diag` | error mapping: source maps, positioned diagnostics with codes and severities, a fixed-capacity deduplicating sink, caret reports, and bridges that turn `lang.own` findings and resource refusals into uniform messages |
| `lang.engine` | IR virtual machine with checked arithmetic and step budgets |
| `lang.wasm`, `lang.target`, `lang.disasm`, `lang.compact` | backends: wasm32 encoder, multi-target tables, disassembler, 5-byte bytecode |
| `lang.depgraph` | the module dependency graph as a library: content hashes, import edges, topological order, cycle detection, and a recheck plan whose change set touches only the connected modules |
| `lang.derive` | deriving from a schema: field-wise equality, show text, JSON with verbatim-escape quoting, FNV-1a fingerprints, and an emitter that writes paste-ready source |
| `lang.driver`, `lang.runtime`, `lang.measure` | nuxc pipeline, runtime profiles, resource accounting |
| `lang.fmt`, `lang.lint`, `lang.repl` | formatter, linter, REPL driver |

## net — networking

| Module | Contents |
| --- | --- |
| `net.url` | URL parsing into scheme/host/port/path/query/fragment + RFC 3986 percent-encoding and decoding |
| `net.dns` | offline name resolution: hosts table, CNAME chains with loop guard and depth limit, TTL expiry on an injected clock, search domains |
| `net.ip` | IPv4/CIDR: strict parse/format, prefix masks, network/broadcast/host count, containment, private/loopback/link-local classification |
| `net.backoff` | retry policies with exponential delay and jitter |
| `net.registry` | service registry |

## text — text processing

| Module | Contents |
| --- | --- |
| `text.diff` | Levenshtein edit distance (rolling-row DP) + line diff with unified-diff rendering |
| `text.regex` | reachability regex engine: literals, escapes, byte classes, quantifiers, groups, alternation, edge anchors; boolean match + leftmost-shortest search |
| `text.json`, `text.search` | JSON handling, text search |

## game — game development

| Module | Contents |
| --- | --- |
| `game.grid` | tile-grid world: bounds-checked movement, solid-tile collision, rectangle collision, BFS pathfinding |
| `game.window`, `game.sprite`, `game.input` | windowing, sprites, input |

## physics — simulation

| Module | Contents |
| --- | --- |
| `physics.vec2` | deterministic integer-scaled 2D vectors: arithmetic, dot/cross, normalize, exact 90-degree rotation, AABB overlap |
| `physics.math`, `physics.body`, `physics.world` | math helpers, rigid bodies, world stepping |

## os — operating system resources

The platform resource layer. `docs/OS_RESOURCES.md` is the guide and the
capability matrix; the modules are models in pure Nux, testable on any
machine without a kernel or FFI in the loop.

| Module | Contents |
| --- | --- |
| `os.platform` | kernel name to Platform record: the capability matrix, path/exe/config/service conventions, the runtime one-byte backslash separator |
| `os.win` | registry hive model (five roots, typed values, tombstone deletes), PE image resources (real RT_* types), service control manager states, fixed-capacity event log |
| `os.linux` | procfs tables with lexer-style saturation, sysfs paths, cgroup v2 cpu.max/memory.max grammar, readiness poller with interest sets, signal mask and FIFO pending queue, systemd unit names and files |
| `os.mac` | bundle layout and required Info.plist keys, property lists with XML escaping and exact round trips, launchd jobs, Mach port rights, extended attributes |
| `os.other` | kqueue queues, rc.d services, WASI preopens with ENOTCAPABLE refusals, interrupt vector tables with deterministic fire order, MMIO block maps, the generic OS handle table |
| `std.scaffold` | the front door: blueprints that validate resources against targets, compose the per-kind library stack, and emit the manifest and file tree |

## gfx — graphics

| Module | Contents |
| --- | --- |
| `gfx.canvas` | a fixed-size framebuffer over a 16-color palette: Bresenham lines, midpoint circles, rectangle fill and stroke, a 3x5 font over printable ASCII, sprite blits clipped at both edges, and three printable renders — ASCII art, P1 bitmap, P3 decimal RGB — plus a change ring that records only the cells that moved |

## Other categories

| Category | Modules |
| --- | --- |
| `ai` | agent, llm, nn, moe, rl, nlp, vision, speech, audio, tensor, optim, gpu |
| `db` | kv, graph, vec, vecstore |
| `quantum` | qubit, gates, circuit, complex |
| `crdt` | text (CRDT) |
| `hw` | riscv (RV32I assembler + emulator) |
| `interop` | ffi (C ABI) |
| `nuxml` | ml framework: linalg, tensor, autograd, model, tree, cluster, features, dataframe, stats, evaluate |
| `synapse` | nn, tensor, autograd, optim, gpu |
| `nova` | realtime |
| `nuxstd` | bare-metal stdlib variants (bare, core, tiny) |
| `verify` | properties, model (bounded explicit-state model checking with shortest counterexample paths), resources (ledger with per-kind budgets, a global ceiling, owner-only release, leak audits with site lines, and the platform capability gate) |
| `tools` | docs |

## Benchmarks

Micro-benchmarks for the capability modules live in `benchmarks/`:
`bench_tape.nux`, `bench_tasks.nux`, `bench_model.nux`, `bench_own.nux`,
`bench_os.nux`, `bench_gfx.nux`.
Each is deterministic (Lehmer RNG workload, fixed seed) and reports ticks
from the CPU timestamp counter; `benchmarks/README.md` is the ledger where
recorded runs are committed with their machine. How the language's
capabilities compare with other systems languages is tracked in
`docs/BEATS_BLOOD.md`.

## Example: importing across categories

```nux
import "std.heap";
import "std.sort";
import "std.log";
import "net.url";
import "net.dns";
import "net.ip";
import "text.regex";
import "physics.vec2" as v2;
import "game.grid";

func main() {
    # sort with std.sort, schedule with std.heap, log through std.log,
    # parse endpoints with net.url, resolve names with net.dns,
    # match addresses with net.ip, filter with text.regex,
    # step physics with physics.vec2, run a world with game.grid -
    # all in one binary, zero dependencies.
}

main();
```
