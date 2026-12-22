# Bootstrapping Nux

The goal is stated plainly: the compiler, the standard library and the build tools
are written in Nux and build with themselves. Nothing in the toolchain after the
first hop is written in C, C++, Rust or anything else.

## The chain

```
stage0   a prebuilt nuxc binary, produced once by the Rust implementation
   │     (checked in, hash recorded in bootstrap/stage0.lock)
   ▼
stage1   the Nux compiler, compiled BY stage0
   │     front end + typeck + check + verify + MIR + isel, all Nux source
   ▼
stage2   the Nux compiler, compiled BY stage1
   │
   ▼
fixed point   stage1 and stage2 must be byte-identical
```

Two properties make this worth doing rather than theatre:

1. **The fixed-point check.** stage1 is the first compiler built by a Nux compiler.
   If stage1 and stage2 differ, one of the two compilers miscompiled the other —
   and that is a bug no amount of ordinary testing reliably finds. Comparing bytes
   finds it every time.
2. **The seed is pinned.** `bootstrap/stage0.lock` records the seed binary's hash,
   host and source commit. A rebuild from a different seed is a different toolchain,
   and the manifest makes that visible instead of invisible.

## Rules

- **After stage1 exists, no other language enters the chain.** A change that needs
  a Rust or C++ build step to produce the compiler is rejected, however convenient.
- **The seed is never rebuilt as part of a normal build.** It is used, hashed and
  left alone. Rebuilding it is a deliberate act with its own procedure (§ below).
- **Every stage is checked and verified before it is used.** A compiler that fails
  `nux check --profile P2` on its own source does not get to compile anything else.
- **The stdlib is built before the compiler.** `nuxstd` is the compiler's dependency;
  building it first means a library regression fails the bootstrap at the earliest
  possible point.

## Commands

```bash
nux self verify        # check the seed hash, refuse to continue if it does not match
nux self build         # stage0 -> stage1 -> stage2, then compare stage1 and stage2
nux self test          # run the test suite with the freshly built compiler
nux self hash          # print the hash of a binary, for recording in stage0.lock
nux self diff          # show where stage1 and stage2 disagree, if they do
```

Exit codes follow the driver: 0 ok, 1 build failed, 3 verification failed,
5 internal (which is what a fixed-point failure reports).

## The seed, honestly

The first compiler has to come from somewhere. Ours is the Rust implementation in
`nux/nux_oleg/nux_dist`, built once, pinned by hash, and never touched again.

This is the same compromise Rust, Go and Swift all made, and the same criticism
applies: you are trusting a binary you did not build from the source in front of
you. The mitigation is not to pretend otherwise, it is to make the trust explicit:

- the seed's hash is in `bootstrap/stage0.lock`, in the repository, reviewed like
  code;
- `nux self verify` refuses to run if the seed does not match;
- the seed's source is in the same repository, so it *can* be rebuilt and compared;
- the seed is used only to produce stage1. Everything shipped after that is produced
  by Nux.

A stronger property — a diverse double compilation, where a second independent
implementation reproduces the same binary — is the right long-term answer and is
not implemented here. Saying so is part of the record.

## Regenerating the seed

Only when the seed must change (a compiler bug that prevents bootstrapping, or a
host that is no longer supported):

1. Build the Rust implementation from `nux/nux_oleg/nux_dist` at the recorded commit.
2. `nux self hash <binary>` and record the output in `stage0.lock`, with the date
   and the reason.
3. Run the full chain and confirm the fixed point still holds.
4. Review the lockfile change like any other: a changed seed hash is a change to
   the trust base of the entire project.

## Status

Honest, as of this commit:

| Piece | State |
|---|---|
| `nuxstd` pure-Nux library | written, compiles under `nux check`; the first thing the chain builds |
| self-build driver (`nux self ...`), fixed-point comparison, seed verification | written |
| stage1 compiler pipeline in Nux (front end → MIR → isel → image) | written, wired to the passes in `nux/compiler/` |
| seed binary checked in | **not yet** — `stage0.lock` records `PENDING`, and `nux self verify` fails loudly until a real hash is recorded |
| stage1/stage2 fixed point demonstrated on hardware | **not yet** — this needs the seed and a full front end, which is the remaining work |

The two "not yet" rows are the honest gap. Nothing above them is claimed to be more
than source that exists and is consistent.
