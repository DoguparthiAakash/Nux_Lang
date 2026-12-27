# Playground

`playground/index.html` is a fully self-contained online runner (like an online compiler) hosted via GitHub Pages.

## What it does

- Mirrors the real pipeline of `lib/lang/engine.nux`: `lex -> parse -> lower -> run` (the `run_source()` path).
- Checked arithmetic with deterministic traps: overflow, division by zero, out-of-bounds indexing all halt with a clear message — same semantics as native.
- Step budget (1,000,000 steps) so infinite loops cannot hang the browser tab, matching the engine's budget model.
- Deterministic output: no clocks, no randomness.

## Using it

1. Repo Settings -> Pages -> Source: `Deploy from a branch`, branch `main`, folder `/ (root)`.
2. The playground will be live at `https://doguparthiaakash.github.io/Nux_Lang/playground/`.
3. Open it, pick an example from the dropdown or write your own, press **Run** (or Ctrl+Enter).

## Built-in examples (mirrored from examples/)

hello, fizzbuzz, fibonacci, checked_math (shows a trap), result (Ok/Err + match), primes (arrays + bounds).

## Notes

- Zero external dependencies: one HTML file, no CDNs, no build step, no telemetry.
- The browser interpreter is a faithful port of the engine semantics, not the native runtime itself; `--emit=wasm/asm` backends remain CLI-only.
