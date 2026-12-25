<p align="center">
  <img src="nux/nux_oleg/vscode_extension/icons/logo.png" width="200" alt="Nux Logo" />
</p>

# Nux Language

Nux is a universal, highly portable systems programming language designed to run anywhere — from ancient 8-bit microcontrollers to modern 64-bit multi-core processors — without modification. Built with a focus on speed, cross-hardware compatibility, and modern developer ergonomics, Nux bridges the gap between high-level ease of use and low-level hardware control.

## Features

- **Universal Portability**: Write once, run anywhere. The Nux MicroVM allows code to execute natively on almost any architecture.
- **CUG Concept (Create and Use as Go)**: Nux makes it trivial to write drivers and libraries for unknown or legacy hardware in hours instead of months.
- **Hardware Glue (`.nuxg`)**: Abstract away hardware specifics using `.nuxg` files. Define custom registers, link hardware-specific libraries, and map physical memory dynamically using `@hardware("Name")`.
- **Nux Environments (`.nuxenv`)**: Python-style virtual environments for Nux. Isolate your project dependencies, libraries, and compilation caches automatically.
- **JIT & AOT Compilation**: Compile directly to optimized MicroVM bytecode (`.nuxi`) or leverage the tier-based execution model.
- **Pure Nux Standard Library**: Includes built-in `std` libraries (`math`, `memory`, `io`) written entirely in pure Nux, zero external dependencies required. Optimized for safety and portability.

## Installation

### Quick Install (Linux, macOS, BSD)

The easiest way to install Nux is via the official installation script:

```bash
curl -fsSL https://raw.githubusercontent.com/DoguparthiAakash/Nux_Lang/main/install.sh | sh
```

*(Note: If Nux is already installed, this script will pause and interactively ask if you want to Update, Repair, or perform a Fresh Install.)*

### Package Managers (Linux)

Pre-compiled packages for Debian/Ubuntu (`.deb`) and Fedora/RHEL (`.rpm`) are available.

```bash
# Debian/Ubuntu
sudo dpkg -i nux_<version>_amd64.deb

# Fedora/RHEL
sudo rpm -i nux-<version>.x86_64.rpm
```

### Build from Source

Ensure you have the Rust toolchain installed:

```bash
git clone https://github.com/DoguparthiAakash/Nux_Lang.git
cd Nux_Lang
./install.sh
```

### Updating Nux

You can update your Nux installation instantly to the latest version by running:

```bash
nux update
```

### Uninstallation

You can cleanly remove Nux and all its environments using the uninstallation script:

```bash
curl -fsSL https://raw.githubusercontent.com/DoguparthiAakash/Nux_Lang/main/uninstall.sh | sh
```

*(Alternatively, you can run `nux uninstall` if Nux is already in your PATH.)*

## Quick Start

### 1. Initialize a Project

Create a new Nux project and its isolated environment:

```bash
nux init my-project
cd my-project
nux venv
```

This creates a `nux.toml` configuration, a basic `main.nux` file, and a `board.nuxg` hardware file.

### 2. Configure Hardware (`board.nuxg`)

Hardware bindings are defined in `.nuxg` files:

```nux
@hardware("CustomBoard_v1")

# Map a hardware register easily
register(0x40020000) as GPIO_PORTA

# Link hardware libraries
link "lib/gpio.nuxel"
```

### 3. Write Code (`main.nux`)

```nux
import "board.nuxg";
import "std/io";

func main() {
    print("Hello from Nux on CustomBoard_v1!");
}

main();
```

### 4. Run

```bash
nux run main.nux
```

## Safety Profiles and Native Builds

Nux can be built either for the hosted runtime (`nux run`) or **directly to metal**
(`nux build --target ... --emit elf`), with no VM, no bytecode and no GC on the
native path — the same job a C toolchain does, with the safety checks kept.

Four safety profiles decide what a build is allowed to do:

| Profile | Guarantee |
|---|---|
| `P0` | pragmatic: Rust-level memory and thread safety, heap allowed |
| `P1` | deterministic flight: no heap, no GC, bounded stack and loops |
| `P2` | strict: MISRA-style rules, explicit arithmetic, no recursion, no float |
| `P3` | verifiable: contracts mandatory, every public function `#[total]` |

```bash
nux build firmware/main.nux --target nux/targets/cortex-m0.nuxg --emit hex
nux check firmware/main.nux --profile P2 --deny warnings
nux verify firmware/main.nux --strict
nux support bundle -o build.nxsb
```

The design and the honest status of each piece are in
[docs/NUX_NATIVE_SAFETY_ARCHITECTURE.md](docs/NUX_NATIVE_SAFETY_ARCHITECTURE.md).
Fault-tolerant libraries (`std/checked`, `std/validate`, `std/bounded`, `std/fault`,
`std/blackbox`, `std/contracts`) live in `lib/std/`.

### Toolchain internals

| Path | What it does |
|---|---|
| `nux/compiler/nux_lower/mir.nux` | typed MIR, structural verifier, call graph |
| `nux/compiler/nux_backend/regalloc.nux` | linear-scan allocation with a known worst case |
| `nux/compiler/nux_backend/isel_riscv32.nux` | RV32IM selection, checked-arithmetic lowering |
| `nux/compiler/nux_backend/isel_armv6m.nux` | Thumb-1 selection, software divide |
| `nux/compiler/nux_backend/baremetal.nux` | target descriptors, layout, vectors, image writers |
| `nux/compiler/nux_analysis/stack.nux` | worst-case stack depth and chain |
| `nux/compiler/nux_analysis/wcet.nux` | static timing bound, per-instruction costs |
| `nux/compiler/nux_analysis/liveness.nux` | live-in/live-out by dataflow, dead values, interference for allocation |
| `nux/compiler/nux_check/checker.nux` | the safety rules, per profile, over the real syntax tree |
| `nux/compiler/nux_check/lint.nux` | five findings that are not errors: unused parameter, empty block, long function, unreachable block, repeated literal |
| `nux/compiler/nux_lower/constfold.nux` | constant folding and unreachable-block removal |
| `nux/compiler/nux_lower/dce.nux` | dead value elimination driven by liveness, with a closed list of what is never removed |
| `nux/compiler/nux_typeck/units.nux` | dimension checking, erased before codegen |
| `nux/compiler/nux_driver/commands.nux` | `nux build/check/verify/stack/wcet/support` |
| `nux/compiler/nux_vm/interp.nux` | MIR interpreter with a flat memory model: arrays, indexing, and bounds traps |

### Importing

Three forms, all of them checked:

```nux
import "core/sys";                          # whole module, names used qualified
import "core/sys" as sys;                   # whole module under a namespace
from "core/sys" import write, read as rd;   # selected names, optionally renamed
```

A selective import binds only the names you asked for, and `nux doctor` verifies each one
exists in the target — so a typo is a preflight error rather than a link error.

### Data and modelling

`lib/nuxml` is a pure-Nux data stack, in Q16.16 fixed point so a training run is reproducible bit
for bit on any target:

| You know it as | Here |
|---|---|
| numpy | `nuxml/tensor.nux` — up to 4 dims, strides, matmul, softmax |
| numpy.linalg | `nuxml/linalg.nux` — LU with partial pivoting, solve, inverse, least squares |
| pandas | `nuxml/dataframe.nux` — columns, filter, sort, group-by, CSV |
| scipy.stats | `nuxml/stats.nux` — variance, percentiles, correlation, line fit, entropy |
| torch | `nuxml/autograd.nux` — explicit tape, reverse-mode gradients, Linear, SGD, Adam |

### Hardware as data

Assembly is per-CPU: a new chip means new mnemonics, a new startup file, a new register header. Nux describes the
part instead — memory map, peripherals with their register fields, vectors, and which primitive operations it
executes natively — and the compiler derives the rest.

- `nux_hw/descriptor.nux` — the machine description, validated: overlapping regions, misaligned registers,
  overlapping fields and interrupts beyond the vector table are all build errors
- `nux_hw/primitive.nux` — the operation set **below assembly**: 26 operations, each with a per-architecture
  lowering, a real cost, and a documented emulation where the part lacks it
- `nux_hw/portability.nux` — answers "will this program run on that part" before a build, with the gaps and the
  caveats named
- `nux_hw/encode.nux` — machine code, emitted by Nux: RISC-V R/I/S/B/J formats and the Thumb-1 subset, so the
  last step of a build no longer needs an external assembler for the instructions the selector emits
- `nux_hw/disassemble.nux` — the decoder, which exists mainly so the encoder can be checked: encode, decode,
  compare, and a field in the wrong bits is caught without hardware
- `nux_hw/sim.nux` — a functional RV32I simulator, so "it compiles" can become "it computes": emitted bytes are
  loaded and executed, with a step budget and traps rather than hangs
- `nux_hw/driver_uart.nux` — one UART driver for every described part: it resolves the status and data registers
  by field name from the description, so there is nothing to port
- `nux_hw/driver_gpio.nux` — the same for pins, including the parts where direction is one bit per pin and the
  parts where it is two
- `nux_hw/audit.nux` — checks every device access in a program against the description: undescribed registers,
  width mismatches, writes to read-only registers, reads of write-only ones
- `nux_codegen/emit.nux` — MIR to bytes directly: register allocation, block layout, encoding, and the branch fixups
  that need the layout first. No external assembler anywhere in the chain
- `nux_codegen/build.nux` — the whole path in one function: emit, collect symbols, lay out sections, build the image,
  checksum it, and validate it against the target's memory before writing anything
- `boards/msp430g2553/bsp.nux` — a whole board support package: description, validation, POST, drivers resolved by
  role, and a cyclic executive refreshing the watchdog from one place
- `nux/targets/msp430g2553.nuxh` — a real 512-byte-RAM part described in full, with no assembly anywhere

### Fitting in kilobytes

A program declares what it is allowed to cost, and the build fails if it costs more:

```nux
@[budget(ram = 8192, flash = 65536, stack = 1024)]
```

`nux_analysis/footprint.nux` measures static RAM, worst-case stack, code size and per-function frames; the
report ranks the largest frames, because one oversized frame is usually the whole overage. `lib/nuxstd/tiny`
is the runtime subset for 8 KB parts: a polled UART, three printing functions and a 12-byte scratch buffer, no
allocation anywhere.

See [docs/FOOTPRINT.md](docs/FOOTPRINT.md) for the numbers and the trade-offs.

### Replacing C and assembly

The low-level layer is written in Nux, including the parts that are traditionally assembly:

| Traditionally | Here |
|---|---|
| `crt0.S` — zero bss, copy data, call main | `nuxstd/bare/start.nux` |
| vector table in asm or `__attribute__((section))` | `nuxstd/bare/vectors.nux` + `@[interrupt]` |
| `#define` bit arithmetic in a register header | `nuxstd/core/mmio.nux` — `Register`, `Field`, `FieldRef` |
| `volatile` + hand-written barriers | `core/mmio` writes a barrier before and after every device access |
| `__disable_irq()` pairs | `core/atomic.nux` — a nesting critical section |
| linker script written by hand | `nux_backend/script.nux` — generated from the target descriptor, symbols included |
| ISR prologue/epilogue in asm | `nux_backend/trampoline.nux` — per-architecture, generated |
| `putchar` over UART, `HAL_GetTick` | `nuxstd/bare/sys_bare.nux` — bounded UART writes, wrap-safe ticks |
| clock/PLL setup with `while (!lock);` | `bare/clock.nux` — bounded lock wait, revert on failure, derived timings checked |
| watchdog refreshed from a timer ISR | `bare/watchdog.nux` — window watchdog, early and late both counted, reset cause decoded |
| power-on self test bolted on later | `bare/selftest.nux` — RAM march, flash CRC, clock plausibility, and a verdict the caller cannot reinterpret |
| config in a single flash page | `bare/nvm.nux` — two pages, CRC and sequence, survives a brownout mid-write |
| an RTOS for a control loop | `bare/sched.nux` — cyclic executive: fixed periods, per-task deadlines, missed periods counted |
| flash driver that writes and hopes | `bare/flash.nux` — refuses a write that would need an erase, verifies every operation |
| LDREX/STREX or `__atomic_*` | `AtomicU32` with `has_compare_exchange()` telling you the truth per core |

Only three things remain as intrinsics: the stack pointer initialisation the backend emits before `_start`,
the `wfi`/barrier/`cpsid` instructions, and the CAS instruction on cores that have one.

### Packages and documentation

- `nux_pkg/semver.nux` — `1.2.3`, `^1.2.3`, `~1.2.3`, `>=1.2.3`, with the caret's 0.x rule handled
- `nux_pkg/resolver.nux` — one version per package, highest that satisfies every requirement, conflicts
  reported with **both** requirements named
- `nux_pkg/lockfile.nux` — sorted, checksummed, and verified: a package that changed bytes under the same
  version is caught
- `nux_doc/docgen.nux` — API documentation generated from the source, with undocumented declarations listed
  rather than omitted
- `nux_fmt/formatter.nux` — indentation and spacing only: it never moves code across lines, so it cannot
  break a comment or a string, and it is trivially idempotent

### Guides

- [Porting to a new chip](docs/PORTING_GUIDE.md) — descriptor to blinking LED,
  including the parts that are genuinely hard.
- [Safety case template](docs/SAFETY_CASE_TEMPLATE.md) — the argument and the
  evidence, section by section.

## Compatibility

Old code keeps working, and that is enforced rather than promised:

- **Editions.** A file marked `@[edition(2024)]` compiles forever with 2024's rules; new
  rules arrive in new editions. An undeclared file gets the oldest edition, so nothing
  written before editions existed changes meaning.
- **Versioned images.** Every image carries a format and ABI version. Older images are
  upgraded on load; newer ones are refused with a message naming both versions.
- **Deprecations.** A renamed function keeps working and says what to call instead.
  Removal only happens at an edition boundary.

```bash
nux compat src/control.nux     # edition, guarantee, and deprecated names in use
```

The full policy is in [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md).

## Hardware

`nux/targets/catalogue.nux` describes ten parts, smallest first — the range is the claim, and the catalogue is where it is
checked:

| Part | Word | RAM | Notes |
|---|---|---|---|
| ATtiny25 | 8-bit | 128 B | 2 KB flash; no multiply, no divide, no 32-bit access |
| ATmega328P | 8-bit | 2 KB | adds multiply and 16-bit access |
| MSP430G2553 | 16-bit | 512 B | no divide; no compare-and-swap |
| Cortex-M0 | 32-bit | 4 KB | ARMv6-M: no divide, no CAS — both emulated |
| Cortex-M3 | 32-bit | 64 KB | ARMv7-M: everything native |
| Cortex-M4F | 32-bit | 192 KB | adds an FPU, described and deliberately unused |
| Cortex-M33 | 32-bit | 256 KB | ARMv8-M with TrustZone; secure peripheral alias |
| RV32EC | 32-bit | 4 KB | 16 registers, no multiply, no atomics |
| RV32IMAC | 32-bit | 128 KB | the microcontroller RISC-V with everything |
| RV64GC | 64-bit | 16 MB | an application core, same source |

Adding a part is a description, not a port: memory map, peripherals with their register fields, vectors, clock, and the
operations the part executes natively. `nux_hw/portability.nux` then answers "will this program run there, and what will it
emulate" before a build.

## Library status

`lib/` contains Nux, and only Nux. 34 modules that arrived in pull requests written in Rust syntax — `use std::result::…`,
`pub struct`, `pub fn`, `Vec<T>`, closures — live in [`reference/rust/`](reference/rust/README.md) with a porting list. They
were never compilable: the lexer knows `pub` and not `fn`, `struct`, `use`, `impl` or `let`. CI now refuses non-Nux syntax in
the library tree, so the two cannot mix again.

## Installing

Five packages, one payload — the tree is identical everywhere because the standard library and compiler sources are
portable Nux:

| Package | Installer |
|---|---|
| `nux-<v>-linux-x86_64` (`.tar.gz`, optional `.deb`) | `./install.sh` |
| `nux-<v>-macos` | `./install.sh` |
| `nux-<v>-bsd-x86_64` | `./install.sh` |
| `nux-<v>-unix` (generic POSIX) | `./install.sh` |
| `nux-<v>-windows-x86_64` (`.zip`) | `.\install.ps1` |

```sh
installers/build.sh all --version 0.5.0     # builds every package into dist/ with SHA256SUMS
./install.sh --prefix /usr/local            # or ~/.nux by default, no sudo required
```

No sudo, no silent edits to a shell profile, idempotent, and reversible: every path is recorded in a manifest and
uninstall removes exactly those. See [installers/README.md](installers/README.md).

## Continuous integration

`.github/workflows/ci.yml` runs four things on every push:

1. **structure** — checks that hold without a compiler: every file a build list names exists, no retired `///` markers,
   braces balance, every suite in the manifest exists, the installers are executable;
2. **seed** — builds the bootstrap compiler from the Rust tree, allowed to fail because the seed is a separate project's
   problem;
3. **suites** — one job per Nux test suite, so a failure names the suite, and a clear skip when no seed is present;
4. **installers** — builds all five packages, verifies their checksums and uploads them as artifacts.

## Self-hosting

The toolchain is meant to build itself, in one language. Two pieces make that
concrete:

- **`lib/nuxstd`** — the standard library written in Nux: `Option`, `Result`, the
  syscall layer, a first-fit allocator, allocation-free formatting, UTF-8 strings,
  `Vec`, buffered I/O, the fault path, the test harness and SHA-256. Only
  `core/sys` touches the machine, through four hooks.
- **`bootstrap/`** — the chain: a pinned stage0 seed builds the Nux compiler
  (stage1), stage1 builds it again (stage2), and the two must be byte-identical.

```bash
nux run main.nux   # execute in the MIR interpreter — no image, no target
nux doctor         # preflight: build lists, imports, cycles, seed
nux self verify    # check the pinned seed hash
nux self build     # stage0 -> stage1 -> stage2, then compare
nux self test      # run the suite with the compiler that will ship
```

See [bootstrap/README.md](bootstrap/README.md) for the rules, the trust argument
around the seed, and the honest status of what is not done yet.

## License

MIT License
