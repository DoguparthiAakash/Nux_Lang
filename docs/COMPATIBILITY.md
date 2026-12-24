# Compatibility

Two promises, and they are separate mechanisms because they answer separate questions.

| Question | Mechanism | Guarantee |
|---|---|---|
| "Will my **source** still compile after you update the compiler?" | **Editions** | A file marked `@[edition(2024)]` compiles forever, with 2024's rules |
| "Will my **shipped image** still load and run?" | **Format and ABI versioning** | Every image from format 1 onward loads, upgraded automatically |

A third promise covers names:

| Question | Mechanism | Guarantee |
|---|---|---|
| "Will the functions I call keep existing?" | **Deprecations** | A deprecated name keeps working and keeps its behaviour; removal only at an edition boundary |

---

## 1. Source compatibility: editions

A module declares the rules it was written under:

```nux
@[edition(2024)]
```

The compiler applies *that* edition's rules to it. New rules arrive in new editions, and a
module opts in by changing one line — deliberately, once, with the migration in front of
the author.

**The default is the oldest edition.** A file with no declaration gets 2024, because a file
written before editions existed must keep its old meaning. New projects get 2026 from
`nux init`, because new code should start with every safety rule on.

| Edition | Status | Rules |
|---|---|---|
| 2024 | frozen | functions, classes, ownership, `Result` errors; bare arithmetic wraps |
| 2026 | current | explicit overflow operators, contracts, `unsafe assumes`, fault blocks, units, profiles |

An edition is **never removed**. If a future compiler cannot compile a 2024 file, the
edition system has failed and that is a bug, not a policy change.

### What arrived in 2026

| Feature | What changes |
|---|---|
| `overflow_operators` | `+%` wrapping, `+\|` saturating, `+?` checked become available |
| `checked_arithmetic_default` | bare `+ - *` trap on overflow instead of wrapping |
| `unsafe_assumes` | an `unsafe` block must carry an audit id and a justification |
| `contracts` | `requires` / `ensures` / `assumes`, `#[total]` |
| `fault_blocks` | `on fault { … }` and `safe_state { … }` |
| `unit_types` | `@[unit("m/s")]` refinements checked by the type checker |
| `safety_profiles` | `@[profile(P0…P3)]` and the determinism rules |

### Checking before you migrate

```bash
nux compat src/control.nux                 # edition, guarantee, deprecations in use
nux compat src/control.nux --profile 2026  # preview the move without editing
```

The output is a checklist, not a rewrite. Each line names the change and the action:

```
  moving to edition 2026 needs 4 change(s):
    - bare arithmetic now traps on overflow instead of wrapping
      -> either accept the trap, or write +% / +| where wrapping or saturating is intended
    - unsafe blocks must carry an assumption with an audit id
      -> add: unsafe assumes "ID: why this is safe" { ... }
```

---

## 2. Binary compatibility: format and ABI

Every image carries a 64-byte header with a **format version** and an **ABI version**.

- **Format version** is the file layout: sections, header fields, symbol table.
- **ABI version** is the calling convention, struct layout and symbol mangling.

They are separate because adding a header field does not break linkage, while changing a
calling convention does. One number for both would force a format bump for every ABI
change, and an ABI bump for every field.

| | Current | Oldest readable |
|---|---|---|
| Format | 3 | 1 |
| ABI | 2 | 1 |

### The three rules

1. **The format only grows.** A new field goes at the end or into a reserved word. Nothing
   is removed or reordered — the moment a field moves, every old image is garbage.
2. **Old is upgraded, not rejected.** `upgrade_to_current` fills in what an old image did
   not have, using the documented default. Format 2 images get edition 2024, because that
   is the only honest default for something built before editions existed.
3. **New is refused, clearly.** An image from a future compiler is rejected with a message
   naming both versions. Guessing at a format you do not know is how a loader becomes a
   source of silent corruption.

```
$ nux compat --image out/main.elf
image: format 2, abi 2, edition 2024, 4096 B text, ...
  upgraded from format 2 — it will run unchanged
  entry 0x00000000
```

### What binary compatibility does *not* promise

- **Not** that an old image runs on different hardware. Instruction selection is
  target-specific; re-targeting is a rebuild. The loader understands the file, which is a
  different statement.
- **Not** that a new compiler produces byte-identical images. It does not, and it should
  not — that would forbid every optimisation. Reproducibility is per-compiler-version, and
  it is what the stage1/stage2 comparison checks.

---

## 3. Name compatibility: deprecations

When a library function is renamed or moved, the old name keeps resolving with a warning.

The rules:

1. **A deprecated name always keeps its behaviour.** Not usually — always. A deprecation
   that changes semantics is a removal wearing a warning.
2. **Removal happens at an edition boundary, never in a release.** A module pinned to the
   old edition keeps compiling after the name is gone from the new one.
3. **Nothing is removed silently.** `nux compat` lists every deprecated name a file uses,
   and the support bundle carries the same list.

Current table:

| Deprecated | Replacement | Since |
|---|---|---|
| `std/io::print` | `nuxstd/core/io::print` | 2026 |
| `std/io::println` | `nuxstd/core/io::println` | 2026 |
| `std/mem::alloc` | `nuxstd/core/mem::alloc` | 2026 |
| `std/string::String::from` | `nuxstd/core/string::String::from` | 2026 |
| `print_int` | `print` | 2026 |
| `Vec::new_len` | `Vec::with_capacity` | 2026 |
| `runtime::gc_collect` | *(none — there is no GC)* | 2026 |

No entry has a removal edition yet. That is deliberate: nothing has been removed, and a
removal date before there is anything to remove is an empty promise.

---

## 4. What breaks, on purpose

Honest section. These are the changes that a new compiler version may make, and they are
not covered by the promises above:

| Change | Why it is allowed |
|---|---|
| A new diagnostic appears in an existing profile | a checker that finds a real bug is worth the noise; `--deny warnings` is opt-in |
| An optimisation changes generated code | binary compatibility is about loading, not about identical bytes |
| A new edition's rules differ | that is what editions are for; the old edition keeps the old rules |
| A symbol's *address* changes | addresses are not part of the ABI; names and calling conventions are |
| `MIN_FORMAT_VERSION` rises | a release note names the date, and rebuilding is the fix |

---

## 5. The short version

- Pin a file's rules with `@[edition(2024)]` and it compiles forever.
- Images carry versions, old ones are upgraded, new ones are refused with a clear reason.
- Renamed functions keep working; removal waits for an edition.
- `nux compat` tells you where you stand, on a file that may not even compile.

If any of those three turns out to be false in practice, that is a bug worth filing — the
promises are meant to be checkable, not aspirational.
