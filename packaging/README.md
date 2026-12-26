# Nux_Lang Packaging

Installers for Windows, macOS, and Linux. All builds are deterministic
(`hermetic` preset): same source + same profile = same binaries.

## Presets

| Preset    | Mode     | Opt | Target  | IO      | Use case             |
|-----------|----------|-----|---------|---------|----------------------|
| dev       | interpret| O0  | x86_64  | direct  | daily development    |
| release   | compile  | O2  | x86_64  | replay  | shipped binaries     |
| hermetic  | test     | O1  | x86_64  | closed  | CI, reproducible     |
| embedded  | compile  | O2  | riscv32 | closed  | bare-metal / RISC-V  |

Choose how a program runs with flags (see `lib/lang/runtime.nux`):

```
nuxc --mode=compile --target=aarch64 -O2 --io=replay app.nux
nuxc --preset=embedded firmware.nux
nux --mode=repl --io=direct
```

## Linux (`.deb` / tarball)

```sh
./build.sh --preset=release
sudo packaging/install-linux.sh                 # /usr/local
sudo packaging/install-linux.sh --prefix /opt/nux
packaging/install-linux.sh --uninstall
```

## macOS (`.pkg` / Homebrew)

```sh
./build.sh --preset=release
sudo packaging/install-macos.sh                 # arch-aware prefix
brew install packaging/nux.rb                   # formula, builds from source
packaging/install-macos.sh --uninstall
```

## Windows (MSI-less installer / winget)

```powershell
./build.sh --preset=release
./packaging/install-windows.ps1                 # %ProgramFiles%\Nux + PATH
./packaging/install-windows.ps1 -Uninstall
```

## Layout

- `bin/nuxc` — compiler driver (modes: interpret/compile/check/test/doc)
- `bin/nux` — REPL (transcript-recorded, replayable)
- `lib/nux/std/` — self-hosted standard library (zero external deps)

## Uninstall

Every installer has a symmetric `--uninstall` / `-Uninstall`; nothing is
written outside the chosen prefix except PATH entries and the `NUX_STD`
env var, both removed on uninstall.
