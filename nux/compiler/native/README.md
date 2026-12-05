# Nux native preview 11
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


Windows x64 Preview 9 uses native Bonfort and Nuxe executables. See the [Windows guide](../native/WINDOWS.md). Python, Tk and wheel instructions below apply only to older hosts or optional tests.

The Windows x64 preview compiles applications directly from Nux to LLVM IR
in memory. LLVM optimizes and emits machine code. LLD links Windows
executables against Kernel32 and, when needed, Ntdll for stack and memory routines. No C/C++ source, external assembler, VM,
Rust installation, Windows SDK or Visual Studio is needed for this path.
The installed Nux SDK remains unchanged.

The compiler needs LLVM-C.dll and lld-link.exe in the LLVM bin directory
under Program Files. Set NUX_LLVM_BIN to an absolute path to use another
installation. The LLVM library must include the requested target.
Generated Windows executables do not need LLVM or the compiler.

```powershell
.\nux-next.cmd run typed.nux
.\nux-next.cmd build typed.nux out\demo.exe
.\nux-next.cmd targets
.\nux-next.cmd build typed.nux out\arm.exe --target windows-arm64
.\nux-next.cmd object example.nux out\sum.o --target cortex-m4
.\test-native.ps1
```

## Preview 7 workflow

The installed nux command accepts a source file or finds the nearest
Bonfort.toml when no file is given. Within a project use the following.

| Command | Purpose |
| --- | --- |
| nux new NAME [--lib / --nuxe / --window] | Create a project with a starter smoke test |
| nux build / nux run | Build or build and execute |
| nux check | Check source and tests without linking or execution |
| nux test [--list] [--filter TEXT] | Discover or run matching tests and report failures |
| nux inspect | Print manifest, target, imported modules, records and function signatures |
| nux inspect file.nuxe | Validate bundle checksum and print metadata, payload size and hash |
| nux doctor [--json] | Probe tools, compile and run a temporary example, check project dependencies |
| nux fmt [--check] | Normalize indentation, trailing whitespace and final newline |
| nux fix [--apply] | Preview or apply formatting and validated missing-semicolon repairs |

Bonfort provides the same project commands. Standalone nux check and
inspect accept --target and --tiny. Test, fmt and fix accept a single
.nux path. Use project commands without paths for locked dependencies.
The formatter preserves strings and the prevailing line ending. Fix
attempts up to eight simple end-of-line repairs per file. It refuses
ambiguous syntax and candidates that fail checking. Review its diff
before applying. Neither tool changes dependencies or refreshes locks.

Check performs front-end validation. Unused generic bodies are checked
when specialized. Linking errors and runtime failures still require
build and test. Generated app smoke tests verify the toolchain only.
Add application-specific tests under tests/.

## Control flow

Use let for an immutable local and var for a mutable local. Functions
can return early from nested loops and branches. All paths must return
a value when a result is required. A loop alone does not establish
that a function always returns. Inferred results use the first return's
type. Use else if to chain conditions. Break exits the innermost loop
and continue advances it. Write both keywords in lowercase. Owned
locals are released on each exit path. See flow.nux.

## Optional portable apps

See the [Bonfort and Nuxe guide](../bonfort/README.md) for projects, portable bundles, graphics libraries and the wasm32-nuxe object target.

## Arrays and loops

```nux
use stats;
type Samples = [i16; 4];

func main() {
    var samples: Samples = [3, -1, 4, 2];
    for i in 0..len(samples) {
        samples[i] += 1;
    }
    println(stats_mean(samples));
}
```

Aliases give an existing type another name. Use a struct for a distinct
type. Declare aliases before using them. Decimal and hexadecimal integers
such as 0xff follow the same range rules.

Fixed arrays hold 1 through 256 scalar values. Length is part of the
type. Use [0; 16] to repeat a value evaluated once. Without an annotation
the first item determines the element type. Assignment copies an array.
Borrow the whole array with & or &mut to avoid a value copy. Index reads
and writes are checked. Negative and out-of-range indices exit with
status 1. Element borrows, nested arrays and heap-owned elements are
unsupported. Arrays work with --tiny but can consume substantial stack.

A range start..end excludes end, evaluates endpoints once and skips
empty or descending ranges. The loop variable is immutable. Iterating
directly over an array visits a snapshot in index order. Use a range
to modify elements in place. Numeric bindings and elements support +=,
-=, *=, /= and %= with the ordinary arithmetic checks.

## Numeric built-ins

| Functions | Rules |
| --- | --- |
| min, max, clamp | Integers, ordered clamp bounds |
| abs, sqrt | Absolute value for integers and floats, square root for floats |
| wrapping_add, wrapping_sub, wrapping_mul | Integer arithmetic modulo the type width |
| saturating_add, saturating_sub | Integer arithmetic limited to the type bounds |
| popcount, leading_zeros, trailing_zeros | Unsigned bit counts, zero has a full width of leading and trailing zeros |
| rotate_left, rotate_right, swap_bytes | Unsigned values, rotation counts modulo the width |

These built-ins retain the first argument's type. Other arguments must
convert safely to that type. abs of the most negative signed integer
fails. Floating sqrt of a negative input produces NaN. Ordinary integer
arithmetic still checks overflow.

Run test-arrays.ps1 for positive, compile-failure and runtime-failure
tests. benchmark.ps1 compares kernel.nux to an equivalent optimized C
loop using Clang and saves both disassemblies under out. The C toolchain
is needed only for the benchmark reference and compiler development.

## Standard libraries and small devices

Use `use math;` at file scope before declarations. Imports are loaded
once from stdlib next to the compiler's out directory. Keep those files
with the compiler. Names share a single scope. There is no package
download or current-directory search. See libraries.nux for executable
examples and the library sources for exact parameter types.

| Import | Operations |
| --- | --- |
| stats | stats_sum, stats_mean, stats_min, stats_max |
| signal | signal_dot, signal_energy, signal_accumulate |
| binary | pack_le32, unpack_le32, fnv1a32 |
| math | math_clamp, math_gcd, math_isqrt (floor, 16 iterations) |
| ai | Ai4, ai_dot4, ai_dense4, ai_relu, ai_argmax4 (first tie wins) |
| graphics | GfxRect, gfx_contains, gfx_rgb565, gfx_blend |
| system | sys_align, sys_elapsed, sys_in_bounds |
| integrity | crc16_step, Sample, vote3, Vote |

Array reductions and dot products use checked signed 64-bit arithmetic. Integer mean truncates toward zero. Prefix sums retain the element type. FNV-1a is a non-cryptographic hash.

AI kernels use four signed 8-bit lanes and a 32-bit accumulator.
The dense neuron adds a signed 16-bit bias, divides toward zero by a
positive unsigned 16-bit divisor, then saturates. Graphics functions
operate on values without a framebuffer. System helpers manipulate
addresses as numbers and never dereference them.

Unsigned bit_and, bit_or, bit_xor, shl and shr retain the first
operand's type. Left shift discards high bits. Counts at least the
operand width fail. assert(bool) stays enabled in optimized builds.
A failed check exits with status 1. For recoverable errors check
result.ok and branch before using result.value or result.address.

Use --tiny with run, build or object to optimize for size and reject
dynamic buffers, string concatenation and cloning. Static string
literals are allowed. This does not bound loops, stack, interrupt
latency or allocations inside platform hooks.

```powershell
.\nux-next.cmd run libraries.nux --tiny
.\nux-next.cmd object sensor.nux out\sensor.o --tiny --target cortex-m4
.\test-libraries.ps1
python -m pip install --target out/emutools unicorn==2.1.4 pyelftools==0.33
python test-sensor.py
```

Python and the emulator packages are optional test dependencies.
The sensor example uses two additional platform hooks. All hooks
must obey the target ABI and must never unwind through Nux code.

| Symbol | Example board contract |
| --- | --- |
| nux_device_read(u32) -> i32 | Read a channel, negative on failure |
| nux_device_write(u32, i32) -> i32 | Publish telemetry, zero on success |

The sensor example accepts 0 through 4095. It publishes only with
two valid identical readings. No quorum or a write failure calls
nux_exit(1). A board port must implement the required safe response
and bound I/O time. A failed write may already have had side effects.

## Reliability limits

The tests inject single-bit message errors and simulate sensor and
write failures. CRC-16 can miss multi-bit errors and is not
authentication. Voting assumes independent samples. Two channels
reporting the same wrong value can defeat it. The example cannot
diagnose stale readings, a stuck CPU or damaged program memory.

This preview is not flight-qualified. Real deployments require a
defined fault model, hardware testing, independent review, verified
startup and recovery, and measured timing and memory budgets including
drivers and interrupts. AI predictions are not used to override checks.

## Target support

Windows x64 is the default and the only tested physical host.
Windows ARM64 supports cross-linking. Object output uses COFF on Windows
and ELF for aarch64-none, riscv64-none (RV64IMAFD), x86_64-none and
cortex-m4 (Thumb). Cross-target tests check file headers. The sensor test also emulates Cortex-M4 execution.

Freestanding objects export nux_start(), which does not return. A board
port provides startup, memory layout, linking and any referenced hooks
using the target's default calling convention.

| Symbol | Contract |
| --- | --- |
| nux_write(pointer, u32) | Write the specified bytes synchronously |
| nux_exit(i32) | Terminate or halt, never return |
| nux_alloc(u64) | Return writable storage or null |
| nux_free(pointer) | Release a previous allocation |

The target may also require arithmetic or memory support routines.
Object output alone is not flashable firmware.

## Direct backend scope

The parser and type checker in lower.hpp handle typed and inferred
bindings, numeric conversions, scalar records, nonrecursive functions,
early returns, if/else, while, short-circuit logic, strings, borrows,
byte buffers and optional byte lookup. Mutable calls may stand alone or form a complete assignment or initializer.
Owned strings and buffers are released at scope exit. Runtime checks
terminate with status 1. Use trusted sources only.

General lists, input, floating-point printing, recursion,
owned record fields and owned returns are currently unsupported. There is
no implicit fallback. Use legacy-run or legacy-build explicitly for the
previous C++ translation path. The full type guide below describes that
backend. The direct backend is implemented in the compiler host in C++.
The translator and selected frontend rules are written in Nux. Rebuilding the compiler
itself still requires MSVC.

## Compiler bootstrap and legacy backend

From this directory, bootstrap once with the installed Nux 0.4 SDK.

```powershell
pwsh -NoProfile -File bootstrap.ps1
.\nux-next.cmd run example.nux
.\nux-next.cmd build ownership.nux out/demo.exe
.\out\demo.exe
pwsh -NoProfile -File test.ps1
pwsh -NoProfile -File test-types.ps1
```

The bootstrap feeds the translator its own source through the old SDK's
integer input and decodes byte output. It then removes the old SDK and
Rust tools from PATH, compiles a seed with MSVC, rebuilds twice, compares
emitted compiler sources and checks two programs before publishing out/nux.exe.

For subsequent changes use the current preview to compile the next one.

```powershell
.\nux-next.cmd self-build out/candidate.exe
```

Keep compiler binaries one directory below the sources. In an x64 Native
Tools prompt invoke out\candidate.exe directly. Check its self-build and
samples before replacing out\nux.exe. Legacy application executables use the
static Microsoft runtime and can run outside the compiler directory.

## Legacy scope

compiler.nux translates a small single-file language. driver.hpp supplies
Windows file handling, CLI and process launch. runtime.hpp supplies strings
and I/O. MSVC checks the generated C++20 and generates optimized machine
code. Only the translator is self-hosted. Use trusted input only.

Define functions before calls and use func main() as the entry point.
Use # line comments. Diagnostics may include generated identifiers.
See typed.nux for declarations, records and function signatures.

## Static types

| Family | Types and defaults |
| --- | --- |
| Signed integers | i8, i16, i32, i64, isize, int (i64) |
| Unsigned integers | u8, u16, u32, u64, usize, byte (u8) |
| Floating point | f32, f64, float (f64) |
| Other scalars | bool, char (Unicode scalar) |
| Owned data | string, bytes, inferred lists and optional values |
| User-defined data | Named structs with typed fields |
| Functions | Inferred or declared parameters and returns, void |

A declaration such as `var count: u16 = 500;` fixes the type.
Omit the annotation to infer it from the initializer. A variable keeps
its type on reassignment. Untyped parameters specialize at each call.
Inferred return paths must agree. Use `-> Type` to declare a result.
Borrow parameters use `&name: Type` or `&mut name: Type`.

Decimal integers default to int, then u64 above the signed maximum.
Decimals and scientific notation default to f64. Assignment accepts
lossless widening and fitting integer constants. A constant can convert
to a float if exactly representable. Use as_f32(0.1) to allow rounding.
Explicit as_TYPE(x) conversions check range. Float-to-integer conversions
also require a whole number. Explicit integer-to-float casts may round.

Arithmetic selects a common type that can represent both operand types.
For example i16 + u16 yields i32, and f32 + i32 yields f64. Mixing
i64 with u64 or f64 requires an explicit conversion. Literals participate
with their default type, so use as_u8(1) for arithmetic confined to u8.
Integer overflow and division by zero raise runtime errors. Floating
arithmetic uses the platform's floating-point behavior.

Use char(65) to construct a Unicode scalar and codepoint(c) to get a u32.
Use buffer() for empty bytes or list(first) for a homogeneous list.
push(items, value) appends and len(items) returns usize. at(items, index)
returns an optional copy, empty for an invalid index. pop(items) moves
the last item into an optional. some(value) and none_like(value) create
optionals. present(item) checks presence, value_or(item, fallback) copies
and take(item) moves out the value or fails if empty. Use pop and take
for move-only elements.

Named structs are distinct even when fields match. End declarations with
a semicolon and initialize fields in declaration order. List and optional
types currently require inference. The legacy backend still relies on C++
for overload resolution, expression parsing and generic specialization.
It is not a complete Nux semantic checker.

## Ownership

Strings have one owner and automatic destruction. Use move(x) to transfer
or clone(x) to copy. Parameters &x and &mut x borrow at the call site
without an extra marker on the argument. Implicit copies and writes through
shared parameters fail compilation. Reads after a move fail at runtime.
Aliasing of mutable parameters is not checked. This subset has no general
lifetime analysis or local reference declarations.

The preview has no imports, classes, bytecode, deployment
or SDK management commands. Use installed nux for legacy programs.
The separate Rust-based build-owned experiment has different syntax and
stronger static checks. Neither backend silently falls back to the other.
