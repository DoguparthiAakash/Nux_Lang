# Repository Layout

This is the map of the repository: what every top-level entry is for, where new files go, and
which moves are still pending. If you are adding something and cannot tell where it belongs,
this file is the answer.

## The map

### Language core

| Entry | What it is |
| --- | --- |
| `nux/` | the compiler tree: `nux/compiler/` (front end, checker, tests), targets, self-hosting sources |
| `lib/` | the pure-Nux standard library. **Nux syntax only** — see the dialect rule below |
| `bootstrap/` | stage0 seed compiler artifacts (`bootstrap/stage0.lock` says whether a seed is pinned) |
| `boards/` | board definitions for microcontroller targets |
| `frameworks/` | framework code layered on the stdlib |
| `cux/` | cux — the CUDA/GPU interop dialect; compiled `.cu` side lives with its probes in `tests/` |

### Product surfaces

| Entry | What it is |
| --- | --- |
| `docs/` | language and library documentation (`LIBRARIES.md`, `IMPORTS.md`, `LANG_FEATURES.md`, ...), plus per-category HTML pages |
| `examples/` | runnable Nux example programs — the good copies (`hello.nux`, `fib.nux`, `imports.nux`, ...) |
| `playground/` | browser playground sources |
| `index.html`, `.nojekyll` | GitHub Pages entry point and the marker that keeps Pages from post-processing the tree |
| `tests/` | scratch and manual probes (mixed dialects, mixed languages). The checked suite lives in `nux/compiler/tests/`, **not** here |
| `reference/` | non-Nux reference material: `reference/rust/` is the Rust-syntax quarantine with its porting list; `reference/dump.txt` is a generated compiler dump |
| `leetcode_solved/` | solution programs used as language exercises |

### Packaging and install

| Entry | What it is |
| --- | --- |
| `installers/` | **the canonical package builder** — CI checks `installers/build.sh`, `installers/lib.sh` and the per-platform scripts exist and are executable |
| `packaging/` | older per-OS install scripts (`install-linux.sh`, ...) kept for reference |
| `Nux_Installers/`, `nux_1.0.0_amd64/` | historical installer bundles |
| `install.sh`, `uninstall.sh` | **stay at the root**: README's `curl ... | sh` install commands point at these exact paths |
| `Install Nux.bat`, `setup.ps1`, `nux_installer.ps1`, `installer.cs`, `uninstaller.cs`, `build_setup.bat` | Windows installer entry points and helpers |
| `build_packages.sh`, `package_linux.sh`, `make_zip.ps1` | release packaging helpers |

### Legacy and experimental trees

Kept in place; consolidation candidates, not moved while installers may still reference them:

| Entry | Note |
| --- | --- |
| `nux_core/` | earlier core-tree snapshot |
| `nux_ml/`, `nux_ml_cuda/` | ML stacks predating `lib/nuxml/` and `lib/synapse/` |
| `nux_ui/` | UI stack predating `lib/std/gui.nux` |
| `hello_nux/` | early demo tree |
| `packages/` | generated package output |
| `bin`, `nux.rb` | loose launcher script and a Ruby helper |

### Repository config

`.github/` (workflows: `ci.yml`, `release.yml`), `.gitattributes`, `.gitignore`, `.kilo/`, `LICENSE`, `CHANGELOG.md`, `README.md`.

## Where new files go

1. **A stdlib module** goes to `lib/<category>/<name>.nux`, written in Nux syntax (`class` with `var` fields,
   `func` methods, `import "core/..."`), with self-tests and a row in `docs/LIBRARIES.md`. When it is ready
   to be linked, it also gets a suite in `nux/compiler/tests/` and a manifest entry.
2. **Rust-syntax code never goes into `lib/`.** The lexer knows `pub`; it does not know `fn`, `struct`, `use`,
   `impl` or `let`. Rust-syntax material goes to `reference/rust/` with an entry in its porting list.
3. **A language feature** gets: the implementation, a section in `docs/LANG_FEATURES.md` (or a new doc),
   an example under `examples/`, and a suite under `nux/compiler/tests/`.
4. **A runnable demo** goes to `examples/`. A throwaway probe goes to `tests/`.
5. **Generated output** (dumps, artifacts) never stays at the root — put it under `reference/`.
6. **Documentation** goes to `docs/`; images referenced by docs belong in an `assets/` directory.

## Pending moves (manual, binary files)

Binary files cannot be moved cleanly through the contents API, so these stay at the root for now and need
one manual `git mv`:

- `Screenshot_2026-07-14_18-36-33.png` and `WhatsApp Image 2026-07-13 at 1.17.04 PM.jpeg` -> `assets/`
  (then update whatever embeds them);
- `test_class.nuxc` and `test_gpu2.o` -> `reference/artifacts/` (compiled scratch outputs).

Everything else that could be ordered with a commit has been: eleven root test/scratch files moved to
`tests/`, the compiler dump to `reference/dump.txt`, and the root `hello.nux` deleted — `examples/hello.nux`
already existed and is the copy that documentation links to.
