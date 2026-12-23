# Installers

One directory per platform, each with its own package format, its own installer and **its own binary**.

| Directory | Produces | Binary | Installer |
|---|---|---|---|
| `linux/` | `.tar.gz`, `.deb` when `dpkg-deb` is present | static ELF, no libc | `./install.sh` |
| `macos/` | `.tar.gz` | Mach-O | `./install.sh` |
| `bsd/` | `.tar.gz` (`.txz` with the same content) | ELF, FreeBSD ABI | `./install.sh` |
| `unix/` | `.tar.gz` | none — sources only | `./install.sh` |
| `windows/` | `.zip` | PE | `install.cmd` |

```sh
installers/build.sh all --version 0.6.0   # every platform this machine can build for
installers/build.sh linux                 # just one
```

A platform whose toolchain is missing is reported and **skipped**, not failed: a package with no binary in it is worse than
no package, and a build that stops at the first missing cross-compiler is a build nobody can run.

## The binary

Each package contains a launcher built from assembly for that platform: `installers/launcher/linux-x86_64.s` is three
syscalls and an exit, statically linked, with no libc and no dynamic loader.

It prints the version and the platform, says where the toolchain lives, and tells the user what to run next. That is a real
binary doing a real job — a package whose `nux` is a shell script is a package that needs a shell to start its own compiler.

Building it per platform is not a cross-compilation problem to solve, it is the wrong machine: Mach-O needs Apple's
assembler and PE needs mingw. So `.github/workflows/ci.yml` builds each package **on its own runner** — `ubuntu-latest`,
`macos-latest`, `windows-latest`, and a FreeBSD VM — and uploads them as artifacts.

## What every installer keeps

1. **No sudo by default.** `~/.nux` on POSIX, `%LOCALAPPDATA%\Nux` on Windows; a system prefix is opt-in.
2. **No silent edits.** The PATH line is added once, marked with a comment, and `--no-path` skips it entirely.
3. **Idempotent.** Running it twice produces one installation.
4. **Reversible.** Every path is recorded in `MANIFEST`, and removal walks that list backwards using `rmdir` rather than
   `rm -rf`, so a wrong manifest cannot delete something that was not installed.

## Platform differences that are real

- **Linux** checks that the static launcher runs after installing, and only mentions `ldconfig` if a shared library was
  installed — a static binary does not need it, and saying otherwise teaches people to ignore the message.
- **macOS** mentions `xattr -d com.apple.quarantine` for a binary that arrives through a download.
- **BSD** notes that `pkg info -l nux` lists what an installed package owns.
- **Windows** ships a `.cmd` wrapper as the entry point, because Windows refuses an unsigned `.ps1` by default and the
  refusal reads like a warning about the package rather than a setting on the machine. The wrapper calls PowerShell with
  `-ExecutionPolicy Bypass` for one process: nothing changes on the machine, no administrator rights, no policy edit. A
  POSIX script is included for WSL and Git Bash and says what it is.
- **Generic POSIX** says plainly that a native package is better if the system has one.

## Source-only packages are legitimate

`installers/build.sh all` on a machine with no cross-toolchain produces packages without binaries. The installer says so:

```
  this package has no compiler binary; sources only
  build it with: nux self build
```

That is the honest state while `bootstrap/stage0.lock` says `sha256 = PENDING`.
