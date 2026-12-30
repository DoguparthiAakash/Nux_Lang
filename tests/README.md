# tests/ — scratch and manual test files

This directory holds the loose test scripts that used to sit in the repository root. They are
**not** the checked test suite: the suite that CI runs lives in [`nux/compiler/tests/`](../nux/compiler/tests/)
and is listed in its `tests.nux` manifest.

Nothing in here is compiled, linked or gated on. Each file is a one-off a developer ran by hand
at some point, kept for reference. Dialects and languages vary per file — that is expected.

| File | What it is |
| --- | --- |
| `test_aliases.nux` | one-off check of `fn greet()` style declarations (Rust-style dialect probe) |
| `test_array.nux` | array / `tensor_get` indexing probe |
| `test_class.nux` | `class Point` with methods, `new Point()`, `let` binding probe |
| `test_cux.nux` | cux (CUDA interop) loader probe: `cux_load` + `cux_call` against `test_ext` |
| `test_out.nux` | import of `math` / `io` and `factorial` output probe |
| `test_std.nux` | import of `std.math` / `std.fs` and `max()` probe |
| `test_gpu.nux` | `gpu_map` unified-memory probe |
| `test_ext.rs` | Rust `extern "C"` callback used by `test_cux.nux` |
| `test_gpu.cu` | CUDA managed-memory probe (first variant) |
| `test_gpu2.cu` | CUDA managed-memory probe (second variant) |
| `san.nux` | streaming native translator draft, preserved verbatim, incomplete mid-edit |

`test_ext.rs` and the `.cu` files are foreign-language sources on purpose: they are the other
side of the cux/GPU probes above.

Binaries from the same scratch pile (`test_class.nuxc`, `test_gpu2.o`) and the root screenshots
stay at the repository root for now — they cannot be moved cleanly through the content API; see
`docs/REPO_LAYOUT.md` for the pending manual moves.
