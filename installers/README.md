# Installers

Five packages, one payload. The tree is identical on every platform because the standard library and the compiler
sources are portable Nux — a package that differed per system would be packaging a different language per system.

| Package | Format | Installer the user runs |
|---|---|---|
| `nux-<v>-linux-x86_64` | `.tar.gz` + optional `.deb` | `./install.sh` |
| `nux-<v>-macos` | `.tar.gz` | `./install.sh` |
| `nux-<v>-bsd-x86_64` | `.tar.gz` | `./install.sh` |
| `nux-<v>-unix` | `.tar.gz` | `./install.sh` |
| `nux-<v>-windows-x86_64` | `.zip` | `.\install.ps1` |

## Building

```sh
installers/build.sh all                 # every platform, into dist/
installers/build.sh linux macos         # the named ones
installers/build.sh all --version 1.0.0
```

Each run writes `dist/SHA256SUMS`, in the format `sha256sum -c` reads. A download page without checksums asks for trust
it has not earned.

## What goes in a package

```
bin/            the compiler, when one has been built
lib/nuxstd/     the standard library, pure Nux
lib/nux/compiler/  the compiler's own sources, so the toolchain can rebuild itself
share/nux/      docs, examples, targets, boards, frameworks
install.sh      the installer, and uninstall.sh beside it
VERSION         version, build time, commit, platform
```

The test fixtures, the CI configuration and the vendored Rust tree stay out. A user installing a language does not need
the compiler's own tests, and shipping them triples the download.

## What the installer does, and what it refuses to do

- **No sudo.** The default prefix is `~/.nux`. A system prefix is opt-in via `--prefix /usr/local`.
- **No silent edits.** The PATH line is added once, marked with a comment, and `--no-path` skips it entirely. An
  installer that appends on every run leaves a shell profile nobody can read after five upgrades.
- **Idempotent.** Running it twice produces one installation.
- **Reversible.** Every path created is recorded in `MANIFEST`, and uninstall removes exactly those. It uses `rmdir`
  rather than `rm -rf`, so a wrong manifest cannot delete something that was not installed.

## Source-only packages are normal

If no compiler binary is present when the package is built, the package installs the sources and says so:

```
  this package has no compiler binary; sources only
  build it with: nux self build   (see bootstrap/README.md)
```

That is the honest state today: `bootstrap/stage0.lock` pins the seed with `sha256 = PENDING`, and `nux self verify`
fails by design until it is filled in. A package that claimed to contain a compiler it did not have would be worse than
one that explains what to do next.
