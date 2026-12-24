# Safety Case Template

A safety case is the argument — evidence plus reasoning — that a specific binary is
safe enough to run in a specific place. This template maps the Nux toolchain onto
that argument, so the case is assembled from artefacts the compiler already
produces rather than written from scratch.

Fill in every `<>`. Where a section says "evidence", name the file and the command
that produced it. A safety case with a claim and no evidence is a wish.

---

## 1. System and scope

| Field | Value |
|---|---|
| System | `<name, version>` |
| Binary hash | `<sha256 of the image>` |
| Target hardware | `<chip, board, revision>` |
| Operating environment | `<orbit / altitude / temperature / radiation>` |
| Mission phase covered | `<launch / cruise / operations / all>` |
| Build profile | `<P0 / P1 / P2 / P3>` |
| Toolchain version | `<nux --version, commit>` |

**Evidence:** `nux support bundle -o build.nxsb` (contains all of the above except
the hash, which you compute from the image).

---

## 2. What can go wrong (hazard list)

Every hazard gets an id, a cause, a mitigation, and a reference to the evidence
that the mitigation works. This table is the spine of the case.

| ID | Hazard | Cause | Mitigation | Evidence |
|---|---|---|---|---|
| H-01 | Loss of attitude knowledge | gyro stuck / failed | stuck detector + cross-channel vote | `std/validate`, `fault_injection_test.nux` case 2 |
| H-02 | Wrong actuator command | unit mismatch | checked units in typeck | `nux_typeck/units.nux`, `orbiter_mismatch` test |
| H-03 | Uncontrolled spin after reset | state lost on brownout | two-slot persistent store | `std/fault::PersistentStore` |
| H-04 | Silent memory corruption | single-event upset | TMR + scrubbing | `std/fault::Tmr`, `Scrubber` |
| H-05 | Task overrun | unbounded loop | WCET + cycle budget | `nux wcet`, `std/sched` |
| H-06 | Hang with no evidence | dead bus | bounded waits + blackbox | `std/bus`, `std/blackbox` |
| H-07 | Undefined behaviour in unsafe code | unjustified `unsafe` | audit id per block | `nux support unsafe-report` |
| H-08 | `<add yours>` | | | |

Rule: if a hazard has no evidence column entry, it is not mitigated. It is
acknowledged, which is different.

---

## 3. The safety argument, in four claims

### Claim 1 — The program is memory and thread safe

**Supported by:** ownership and borrow checking (`nux_borrow/borrowck.nux`), rules
NX01xx, and the absence of a garbage collector or a heap in P1 and above.

**Evidence:**
- `nux check --profile <P> --deny warnings` → exit 0
- `nux support unsafe-report` → list of every assumption in the binary
- no `unsafe` block without an id and a sentence

**What is not covered:** hardware behaviour outside the CPU (bus corruption, clock
loss) — see Claim 3.

### Claim 2 — The program is deterministic and bounded

**Supported by:** profile rules NX02xx (no heap, no unbounded loop, no dynamic
dispatch, no recursion) and the stack/WCET analyses.

**Evidence:**
- `nux stack <file> --profile <P>` → worst-case depth and the chain that produces it
- `nux wcet <file> --clock <Hz>` → cycles and microseconds
- both inside the declared budgets, or the build failed

**What is not covered:** cache and pipeline effects. The WCET number assumes
caches are disabled and there is no branch prediction. State that assumption here
and confirm it in the boot configuration.

### Claim 3 — Faults are contained and reach a defined state

**Supported by:** `std/fault` (watchdog policy, TMR, recovery budget, brownout
store), `std/validate` (input believability), `on fault` / `safe_state` blocks.

**Evidence:**
- `nux/compiler/tests/fault_injection_test.nux` passing on **the target hardware**,
  not only in the simulator
- blackbox dump from a soak test, showing faults recorded and recovered
- the safe-state definition, written out: what the actuators do, what is
  transmitted, how long it lasts

**What is not covered:** faults in the safe-state code itself. That code is
`#[total]` and allocation-free by rule, but it should be reviewed by a human as
carefully as anything in the system — it is the last thing that runs.

### Claim 4 — What was verified is what executes

**Supported by:** the bare-metal backend (`nux_backend/baremetal.nux`) emitting the
image directly with no VM, no interpreter and no JIT; `nux build` refusing an image
that links an engine symbol.

**Evidence:**
- the engine-symbol check passing as part of every build
- reproducible build: same source + same target + same toolchain = identical bytes
- the image hash in §1, rebuildable from the commit named there

**What is not covered:** the toolchain itself is not formally verified. That is
the long-term goal (spec §19, phase 5) and, today, the honest statement is that the
compiler is reviewed, tested and self-consistent — not proven.

---

## 4. Residual risks

List what remains, with an honest assessment. This section is what distinguishes a
safety case from marketing.

| Risk | Likelihood | Impact | Accepted because |
|---|---|---|---|
| Single-event upset in unprotected RAM | medium | low | corrected by TMR/scrub; unprotected regions hold no critical state |
| WCET estimate optimistic on a specific core | low | medium | margin factor `<x>` applied to all budgets |
| Compiler bug producing wrong code | low | high | differential tests against reference output; `<n>` hours of soak testing |
| `<yours>` | | | |

---

## 5. Verification log

| Date | Build | Profile | Check | Verify | Stack | WCET | Fault suite | Bundle |
|---|---|---|---|---|---|---|---|---|
| `<date>` | `<hash>` | `P2` | pass | `<n>` proved / 0 unproved | `<n>` B | `<n>` µs | pass | `<file>.nxsb` |

Every row corresponds to an artefact. If a row cannot be reproduced from its
bundle, it does not count.

---

## 6. Review sign-off

| Role | Name | Scope reviewed | Date |
|---|---|---|---|
| Software lead | `<name>` | all | |
| Independent reviewer | `<name>` | unsafe inventory, contracts | |
| Systems engineer | `<name>` | hazards ↔ mitigations | |
| Hardware engineer | `<name>` | target descriptor, errata | |

The independent reviewer's scope should include every entry in the unsafe
inventory. That list is short by construction — the language makes it expensive to
write an unjustified `unsafe` block — which is what makes the review possible in
an afternoon instead of a month.

---

## Appendix A — The unsafe inventory

Paste `nux support unsafe-report` output here verbatim. Each line is an audit id
and the claim the code makes about the hardware. This appendix is the part of the
safety case most likely to be read closely, so keep it short and keep it true.

## Appendix B — Diagnostic and rule coverage

Paste the rule list for the declared profile:

```bash
nux check --list-rules --profile <P>
```

The reviewer's question "what does the tool actually check?" is answered by this
list, not by a description of the tool.

## Appendix C — Fault injection results

Paste the fault suite output, on hardware, with the seed used. A different seed
each release is good practice; the same seed is what makes a failure reproducible.
