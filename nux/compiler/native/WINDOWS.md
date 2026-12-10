# Nux Preview 26 for Windows x64

Run `nux docs` for the offline handbook and installation guide. Use `nux search variance` to find functions.

See [Library groups](GROUPS.md) for API, cloud, AI and systems examples.

See [Resource controls](RESOURCES.md) for functions, run limits and chip targets.

## Write and test a program

Run `nux play` in a writable folder. Enter these lines in the prompt.

```
= 2 + 3
use alignment;
func main(){ println(align_up(17,8).value); }
:check
:run
:save trial.nux
:quit
```

Expect 5, then 24. Run the saved file with `nux run trial.nux`.
Use :show for line numbers and :replace 2 text to change line 2.
:undo removes the last line. :clear discards the buffer. :demo loads
a sample into an empty buffer. Save before quitting or closing.
Saving requires a new filename. :check compiles without executing.
:run starts the program afresh. The = shortcut runs an independent
expression with no access to buffered definitions or variables.
This terminal compiles trusted native code with the bundled LLVM backend.
It is not a sandbox. Use nux test for Bonfort projects.

## Unsigned integers and systems libraries

Use << and >> to shift, ~ to complement and &=, |= or ^= to update
mutable bindings. Arithmetic binds before shifts, then &, ^ and |.
Shift counts must convert losslessly to the left operand's type and
be smaller than its bit width. Left shifts discard bits shifted out.

* alignment checks power-of-two boundaries and overflow. Check .ok.
* bitfield extracts, replaces and rotates u32 bits. Invalid ranges trap.
* ascii classifies and converts ASCII bytes. Invalid hex digits return -1.
* ipv4 packs addresses and compares subnets. Prefixes must be 0 through 32.
* ticks handles wrapping u32 counters. Deadline comparisons require
  distances strictly less than half a counter cycle.

These modules are written in Nux. See native/systems.nux for examples.

## Classic syntax

```nux
use calendar; func main(){ assert(iso_weekday(2000,2,29)==2,"Expected Tuesday"); println("Tuesday"); }
```

Save as weekday.nux and run `nux run weekday.nux`. In a Bonfort project
use `nux add calendar` first. Semicolons end statements and braces group
blocks. Line breaks are optional between tokens. A # comment ends at
the next line break.

Use double quotes for strings and single quotes for ASCII characters.
Character escapes include \n, \r, \t, \0, \\, \' and \". String literals
retain their existing raw backslash behavior. @ and $ can be literal
characters. They have no operator meaning.

Use & for bitwise AND, ^ for XOR and | for OR on unsigned integers.
Arithmetic binds more tightly than these operators. Among them & binds
first, then ^, then |, then comparisons. && and || still short-circuit.
Use parentheses to make masks clear.

```nux
func main() {
    let flags:u32 = 5;
    assert((flags & 1) == 1);
    println('A');
}
```

assert(condition, "message") prints the message on failure and stops.
Like other arguments, the message expression is evaluated on every call.
Use assert(condition) on firmware without a console. For recoverable
32-bit arithmetic errors use the checked library and inspect result.ok.
See native/recover.nux.

Preview 13's readable header is retired. To run an existing readable file
use `nux +preview-13 run file.nux` with Preview 13 installed.

## Compatibility across updates

Classic syntax remains the default. Existing files need no header.
Staging runs frozen examples and compares their output against Preview 11.
Keep Bonfort.lock in version control. A build verifies each locked bundled
revision, using the archived copy if available. An unknown revision fails
without changing the lock. Run `nux lock` only to deliberately refresh the
project after reviewing changes. The SDK includes the previous algorithms
revision used in Previews 8 through 11.

Pin a command in a build script with `nux +preview-11 build` or
`nux +preview-12 run example.nux`. The selected SDK must be installed
alongside this one. Selection clears compiler, linker and module overrides
for that command. There is no automatic downgrade or download. Use only
trusted SDK installations. Unlocked standalone files use the selected
SDK's current libraries.

For original VM-only programs use `nux sdk run old.nux`. Running
`nux run old.nuxi` selects the original SDK, which must be installed
separately. Source tests do not guarantee compatibility for all historical
programs or binary interfaces.


## Imports

Run `nux list` to see the bundled libraries. Standalone source files can
use them directly. In a Bonfort project, first run `nux add calendar`
and commit Bonfort.toml and Bonfort.lock. Review changed dependencies before
running `nux lock` after an upgrade, particularly if you use algorithms.

```nux
use calendar as dates;
func main() { assert(dates::iso_weekday(2000,2,29)==2); }
```

Without an alias, both ordinal and calendar::ordinal are available.
An alias requires qualification for functions, constructors and type names.
Bare imports also expose their bare dependencies. Cycles and conflicting
names fail compilation. Function bodies in imported libraries are checked
when used. Test each public API separately. Native code and local libraries
must be trusted.

See native/modules.nux for executable examples. New modules include

* calendar for Gregorian dates in years 1 through 9999
* checksum for incremental CRC-32 and Adler-32 over byte arrays
* bitmap for bit counts and Hamming distance
* q15 for saturating fixed-point arithmetic
* control for hysteresis and slew limits
* span for unsigned range validation and overlap checks

Checksums detect accidental damage and do not authenticate inputs.
Algorithms now includes upper_bound for ascending arrays.

## Optional Eclipse compiler integration

See [Editor setup](EDITORS.md) for VS Code and Eclipse.

Copy org.nux.compiler_1.1.0.jar to the Eclipse dropins directory.
Set NUX_ECLIPSE_COMPILER to the absolute path of the trusted SDK nux.exe
before starting Eclipse. Copy eclipse/project.xml to .project in a Bonfort
project, choose a unique project name and import it as an existing project.
If .project exists, merge only the buildCommand. Only import trusted projects.
Project changes trigger a whole-project Nux build. Failures appear in Problems.
Use a full build after changing an external dependency.

For headless builds use a dedicated workspace. Automatic builds are disabled
there. From the Eclipse directory run

```
eclipsec -nosplash -application org.nux.compiler.build -data C:\work\nux-ws C:\work\demo
```

From the native source directory, rebuild the optional plug-in with
`./eclipse/build.ps1 <platform-folder> <jdk-folder>`. It uses the Eclipse
Platform resource builder API with Java 17 or newer. Code generation still
uses the Nux SDK and LLVM. The standalone SDK requires no Java installation.



See the [Nux builder guide](BUILDERS.md) for Preview 11.

See the [firmware and service guide](EMBEDDED.md) for Preview 10.


## Preview 9 native libraries and compiler rebuilds

The production compiler loads frontend.dll beside its executable.
frontend.nux defines the lexical state machine, operator precedence and
numeric widening rules. The C++ host still handles input, parsing,
remaining type checks, LLVM lowering and linking. The stage-zero
bootstrap alone has older implementations of the three rules.

Run nux verify-frontend to rebuild the DLL twice in a temporary
directory. The second process loads the first rebuilt DLL. Both must
match the installed binary byte for byte. This tests reproducibility
with the bundled tools and does not authenticate the compiler.
nux rebuild-frontend candidate.dll writes a separate new copy.
Neither command invokes MSVC. A full compiler build still needs MSVC.

Use export func in a source file without main to expose native
routines. For example, export func square(x: f64) -> f64 { return x*x; }
exports nx_square with the platform C calling convention. Parameters
and results must be explicit i32, u32, i64, u64, f32 or f64.
Void results are allowed. Pointers, borrows and owned returns are
excluded. A failing runtime check can terminate the calling process.
Validate inputs and return an explicit status for recoverable errors.

From the extracted SDK root run

```powershell
.\nux.exe verify-frontend
.\nux.exe library native\exports.nux example.dll --tiny
.\nux.exe object native\exports.nux example.o --target cortex-m4
```

Windows DLLs support x64 and ARM64. Freestanding objects may need
platform hooks and compiler support functions. Bonfort source libraries
continue to use ordinary functions. Binary literals such as 0b1010_0011
and separators between integer digits such as 65_535 or 0xff_00
are supported by the direct backend.


Extract the full SDK to a writable directory. Open a terminal there.

```powershell
.\nux.exe doctor
.\nux.exe run native\orbit.nuxe
.\nux.exe new demo --window
cd demo
..\nux.exe build --tiny
..\nux.exe test
..\nux.exe run
```

The portable distribution needs a compatible Windows x64 installation.
It contains LLVM, LLD, the Microsoft runtime DLLs they import, and
Wasmtime. It does not install Python, Tk, Rust, Cargo or Visual Studio.
Keep the folder layout intact. Unset NUX_LLVM_BIN and NUX_COMPILER
to use the bundled tools. The old SDK is available only in the
side-by-side installation.

For execution alone, copy nuxe.exe and wasmtime.dll together with the
license notices. Run nuxe.exe app.nuxe. The host uses Win32 and GDI
for windows and synchronous drawing. It retains the Nuxe v1 bundle
and state-slot ABI. Font metrics and keyboard mapping can differ
from Tk. Apps are trusted input. Checksums do not establish publisher
identity. A native .exe built by Nux does not need the Nuxe engine.

Bonfort reads existing manifests and exact dependency locks. The env
command prepares .bonfort for isolated module snapshots. It does not
install packages or use an existing Python virtual environment.
There is no --wheels option in the native manager. Existing virtual
environments are left untouched. Older Python tools remain in the
source repository for other platforms and regression tests only.

## Implementation and limits

The language libraries and example apps are Nux. The Windows manager,
host and direct compiler backend are C++. The original translator
is Nux. Rebuilding the SDK from source still needs MSVC, LLVM and
third-party sources. This is not a fully self-hosted toolchain.
The Windows port does not change the Linux or macOS host.

For compiler development, use build-windows-hosts.ps1 in the source
tree. It expects the previous compiler and Orbit bundle in out,
and pinned native inputs in out/vendor. These are Wasmtime 51.0.0
x86_64 Windows C API (wt.zip), toml++ 3.4.0 (toml.hpp) and
nlohmann/json 3.11.3 (json.hpp), plus dependency license notices.
The script checks input hashes, builds the tools and stages out/preview-26.

The SDK and desktop engine have substantial resource requirements.
Use freestanding object builds and measured board-specific startup
and drivers for constrained devices. This preview is not qualified
for safety-critical operation or fault tolerance on damaged hardware.

