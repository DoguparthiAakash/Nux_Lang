# reference/rust — library code that is not in Nux syntax

These 34 modules arrived across pull requests #19–#30 written in **Rust syntax**: `use std::result::{Result, Ok, Err};`,
`pub struct`, `pub fn`, `Vec<T>`, `&mut`, `match` with destructuring, closures, `?`, `#[derive]`.

Nux is not Rust and does not accept any of that. The lexer knows `pub`; it does not know `fn`, `struct`, `use`, `impl`,
`let` or `trait`. So nothing in this directory could be compiled, tested or linked — it was library code in name only, and it
sat inside `lib/` where a reader would reasonably assume otherwise.

They are kept, not deleted: the algorithms are real and worth having. They are moved here so that `lib/` means what it says,
and so the port is a task with a list rather than a surprise.

## Porting one

1. Rewrite it in Nux syntax: `class` with `var` fields and an `init`, `func` methods, `Vec[T]`, `Result[T, E]`,
   `import "core/result"` rather than `use std::result::…`.
2. Nux enums carry no payload, so `enum State { Open { reopen_at: i64 } }` becomes a class with a tag field.
3. No closures and no iterator chains: write the loop. That is the house style anyway — it is what the worst-case bounds are
   computed from.
4. Put it back under `lib/` only when it has a test in `nux/compiler/tests/` and an entry in the suite manifest.

## The list

| Module | Lines | What it does |
|---|---:|---|
| `ai/bandit.nux` | 212 | Multi-armed bandits — online decision-making under uncertainty. |
| `ai/boost.nux` | 238 | Gradient-boosted decision trees for tabular regression and ranking. |
| `ai/cf.nux` | 376 | Collaborative filtering: recommendation by deterministic matrix |
| `ai/data.nux` | 217 | Column-oriented in-memory dataset; works with std/json for loading |
| `ai/ts.nux` | 159 | Time-series forecasting: Holt-Winters (triple exponential smoothing) |
| `build/repro.nux` | 214 | Reproducible build records. |
| `crdt/counter_set.nux` | 226 | State-based CRDTs: PN-Counter and OR-Set. |
| `db/lru.nux` | 157 | Bounded LRU cache with per-entry TTL and hit-ratio statistics. |
| `db/merkle.nux` | 203 | Append-only Merkle ledger — tamper-evident history over the KV store. |
| `db/proof.nux` | 170 | Merkle inclusion proofs for db::merkle ledgers. |
| `db/queue.nux` | 238 | Persistent job queue with priorities, leases, retries and dead-letter. |
| `db/skiplist.nux` | 217 | Deterministic skiplist: ordered map with O(log n) expected operations. |
| `dist/clocks.nux` | 158 | Logical clocks: Lamport clocks and vector clocks. |
| `dist/gossip.nux` | 256 | Gossip membership (SWIM-lite) for the dist layer. |
| `dist/raft.nux` | 324 | Raft-style consensus over a deterministic message-passing core. |
| `finance/ledger.nux` | 236 | Double-entry accounting: postings, balances, and audit-ready reports. |
| `lang/compile.nux` | 488 | Compiler front end: AST -> bytecode for the lang::vm stack machine. |
| `lang/module.nux` | 220 | Bytecode module format: serialize, integrity-check and link. |
| `lang/vm.nux` | 294 | Deterministic stack-based bytecode virtual machine. |
| `media/image.nux` | 272 | Image processing library: PPM encode/decode and deterministic filters. |
| `net/rpc.nux` | 207 | RPC framing over the HTTP layer: deterministic request encoding, |
| `std/circuit.nux` | 125 | Circuit breaker for outbound calls — deterministic state machine. |
| `std/fsm.nux` | 182 | Deterministic statecharts: FSMs with typed states, guarded |
| `std/ml.nux` | 49 | // Nux Standard Library: Machine Learning (Swami AI Core) |
| `std/simd.nux` | 201 | Declares fixed-width SIMD operations that the backend lowers to the |
| `std/time.nux` | 126 | All durations are u64 nanoseconds; no floats in timing paths |
| `text/diff.nux` | 263 | Myers diff: shortest edit script between two line sequences, with |
| `text/regex.nux` | 376 | Deterministic regex engine — Thompson NFA construction with a |
| `tools/lockfile.nux` | 218 | Content-addressed lockfile for reproducible builds. |
| `tools/maint.nux` | 284 | Project maintenance: changelogs, release versioning, deprecations, |
| `tools/project.nux` | 352 | Project creation: manifests, semver, dependency resolution, scaffoldin |
| `verify/explore.nux` | 226 | Bounded model checker: exhaustive state-space exploration. |
| `verify/gossip_props.nux` | 250 | Bounded model-check harness for dist::gossip membership. |
| `verify/raft_props.nux` | 208 | Property harness for dist::raft over small deterministic clusters. |

34 modules, 7942 lines.
