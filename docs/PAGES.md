# GitHub Pages — Online Playground

The playground is a single self-contained file: [`playground.html`](playground.html).
It implements the same pipeline as the reference engine
(`source → parse → lower → IR → execute`) in pure client-side JavaScript,
with a step budget like `lib/lang/engine.nux`. No server, no build step,
no dependencies — which keeps the whole thing deterministic and inside
Nux's zero-dependency rule.

## Enabling GitHub Pages (one-time, repo owner)

GitHub Pages cannot be enabled through the API — it is a repository
setting:

1. Repository → **Settings** → **Pages**.
2. **Source**: *Deploy from a branch*.
3. **Branch**: `main`, **Folder**: `/docs`, **Save**.
4. Site is published at:
   `https://doguparthiaakash.github.io/Nux_Lang/`

Then:

- Playground (run Nux online): `https://doguparthiaakash.github.io/Nux_Lang/playground.html`
- Learning path: `/Nux_Lang/LEARNING_PATH`
- Examples: `/Nux_Lang/EXAMPLES`
- Quickstart: `/Nux_Lang/QUICKSTART`

## What the playground supports

The browser engine covers the Stage-1 language surface:

| Feature | Status |
|---|---|
| `fn` definitions with parameters and recursion | yes |
| `let` bindings | yes |
| `while` loops | yes |
| `if` / `else` | yes |
| `print(...)` builtin | yes |
| `#` comments | yes |
| 11 operators: `+ - * / % == != < > <= >=` plus `&& ||` unary `-` | yes |
| i64 truncating division, division-by-zero trap | yes |
| Step budget (2,000,000 IR steps, like the reference engine) | yes |
| Example loader, Ctrl+Enter to run, output console | yes |

Same-source parity: every program in [EXAMPLES.md](EXAMPLES.md) prints
identical output in the playground, under `nux run`, and inside the REPL.

## Notes

- `/docs` is already the documentation root (all module pages and the
  docs hub `index.html` live here), so one setting publishes everything.
- No Jekyll processing is required; the files are plain HTML/Markdown.
- If you prefer a workflow-based deploy later, see
  `.github/workflows/verify.yml` (must be added manually — the token in
  use lacks `workflow` scope).
