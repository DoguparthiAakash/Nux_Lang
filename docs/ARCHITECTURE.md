# Architecture

One page, so that somebody reading the code knows which file to open. Every stage is Nux, and each has one invariant it
maintains for the stage below it.

```
source text
   │
   ├─ nux_lex/{token,lexer}.nux          tokens with spans; `#` is the only comment character
   │        invariant: every token points into the source, so a diagnostic can quote the line
   │
   ├─ nux_parse/{ast,parser}.nux         a tree of ND_* nodes
   │        invariant: every node carries a span, and error recovery skips to the end of a declaration
   │
   ├─ nux_resolve/{resolve,modules}.nux  symbol tables and the module graph
   │        invariant: every identifier resolves to one declaration, and the import graph is acyclic
   │
   ├─ nux_typeck/{typeck,units}.nux      types and dimensions
   │        invariant: no implicit narrowing, and a unit mismatch is an error at the operator
   │
   ├─ nux_borrow/borrowck.nux            ownership
   │        invariant: one owner, shared xor mutable borrows, no borrow outliving its owner
   │
   ├─ nux_check/{rules,checker,lint}.nux safety rules per profile, and the lint findings
   │        invariant: a P1+ build cannot allocate, recurse, or reach a device register it did not describe
   │
   ├─ nux_verify/verify.nux              contract obligations
   │        invariant: a goal is reported proved only when a tactic closed it
   │
   ├─ nux_lower/{lower,constfold,dce}.nux   MIR
   │        invariant: the overflow policy survives, and folding never turns a run-time trap into a build-time one
   │
   ├─ nux_analysis/{liveness,stack,wcet,footprint}.nux
   │        invariant: every budget is a number, and an unknown bound is reported rather than guessed
   │
   ├─ nux_backend/{regalloc,isel_*,script,trampoline}.nux
   │        invariant: allocation has a known worst case, and every MIR op has a lowering
   │
   ├─ nux_hw/{encode,disassemble,sim}.nux    machine code
   │        invariant: the encoder and the decoder are checked against each other and the specification
   │
   └─ nux_codegen/{image,build,emit}.nux     a flashable image
            invariant: the image is validated against the target's memory before it becomes a file
```

## Cross-cutting

| Concern | File | What it guarantees |
|---|---|---|
| Diagnostics | `nux_diagnostics/diagnostics.nux` | a stable code per finding, offline-explainable |
| Compatibility | `nux_compat/{editions,abi,loader,deprecations}.nux` | old source compiles, old images load |
| Hardware | `nux_hw/descriptor.nux`, `nux/targets/catalogue.nux` | a new part is a description |
| Build cache | `nux_self/cache.nux` | a stale object is impossible, not unlikely |
| Bootstrap | `nux_self/{build,compiler,doctor,ci}.nux` | the toolchain builds itself, and says when it cannot |
| Support | `nux_support/support.nux` | one file that replays a failure |

## One syntax, one tree

`lib/` is Nux and nothing else. CI checks it on every push: a module in another syntax is code no tool here can read, so it is
a library in name only. Modules that arrive in another dialect go to `reference/rust/` with an entry on the porting list.

## Where the self-hosting lives

`nux_self/compiler.nux` is the pipeline above, written as one function, and it is the program the bootstrap produces. That
means the compiler's own source is the test of the compiler: every pass in the list has to be good enough to compile the
list.

`bootstrap/stage0.lock` pins the seed that starts the chain. It currently says `sha256 = PENDING`, and `nux self verify`
fails by design until it is filled in — which is the honest state, and the reason the packages ship sources.
