# Nux v2.0 — Complete Language Specification
# Syntax: Brace-delimited, no indentation errors, no ambiguity.

# ========================================
# 1. COMMENTS
# ========================================
# Single-line comment
/* Multi-line
   comment */

# ========================================
# 2. PRIMITIVE TYPES
# ========================================
# Signed:    i8  i16  i32  i64  i128  isize
# Unsigned:  u8  u16  u32  u64  u128  usize
# Float:     f16  bf16  f32  f64  f128
# Other:     bool  char  byte  void  never
# Aliases:   byte=u8, rune=char, index=usize

# ========================================
# 3. COMPOUND TYPES
# ========================================
# Tuple:    (i32, f32, bool)
# Array:    [T; N]           (fixed-size, stack)
# Slice:    &[T]             (borrowed view)
# Vec:      Vec[T]           (dynamic heap array)
# String:   String           (owned UTF-8)
# Str:      &str             (borrowed string slice)
# Map:      HashMap[K, V]
# Set:      HashSet[T]
# Option:   Option[T]        (Some / None)
# Result:   Result[T, E]     (Ok / Err)
# Range:    Range[T]         (start..end)
# Complex:  Complex[f32/f64]

# ========================================
# 4. VARIABLES
# ========================================
var x: i32 = 42;          # mutable by default
var y = 3.14;              # type inferred (f64)
const PI: f64 = 3.14159;  # compile-time constant
var s: &str = "hello";    # borrowed string literal

# ========================================
# 5. OWNERSHIP & MEMORY SAFETY
# ========================================
# @own  — sole owner, freed when scope ends
# &T    — immutable borrow (zero-cost)
# &mut T — mutable borrow (exclusive)
# *T    — raw pointer (unsafe only)

var data: @own Vec[i32] = Vec.new();  # owned
func sum(v: &Vec[i32]) -> i32 { # borrows v, v still valid after }
func fill(v: &mut Vec[i32], n: i32) { v.push(n); }  # mutably borrows

# Move semantics: after move, original is invalid
var a = String.from("hello");
var b = a;          # a is moved to b
# println(a);       # ERROR: use of moved value

# ========================================
# 6. FUNCTIONS
# ========================================
func add(x: i32, y: i32) -> i32 { return x + y; }

# Generic functions
func max[T: Ord](a: T, b: T) -> T {
    if (a > b) { return a; } else { return b; }
}

# Variadic
func sum_all(args: ..i32) -> i32 {
    var total: i32 = 0;
    for (var x in args) { total += x; }
    return total;
}

# Function as value (lambda)
var double = func(x: i32) -> i32 { return x * 2; };
var doubled = [1, 2, 3].map(double);

# Async functions (cooperative multitasking)
async func fetch(url: &str) -> Result[String, Error] { # ... }

# Unsafe functions (disable memory safety checks)
unsafe func raw_ptr_read[T](p: *T) -> T { return *p; }

# SIMD-annotated (compiler emits AVX2/NEON/RVV)
@simd(avx2, neon, rvv)
func vec_add(a: &[f32], b: &[f32], out: &mut [f32]) {
    for (var i = 0; i < a.len; i += 1) { out[i] = a[i] + b[i]; }
}

# No-GC zone (for real-time / kernel code)
@nogc
func isr_handler(vector: u64) { # interrupt service routine }

# ========================================
# 7. CONTROL FLOW
# ========================================

# If-else (braces required, no indentation dependency)
if (x > 0) { println("positive"); }
else if (x == 0) { println("zero"); }
else { println("negative"); }

# While
while (x > 0) { x -= 1; }

# For (C-style)
for (var i = 0; i < 10; i += 1) { println(int_to_str(i)); }

# For-in (iterator)
for (var item in collection) { println(item); }

# Range loop
for (var i in 0..100) { println(int_to_str(i)); }

# Loop (infinite)
loop { if (done) { break; } }

# Match (exhaustive pattern matching)
match (value) {
    0        => { println("zero"); },
    1..10    => { println("small"); },
    n if n < 0 => { println("negative"); },
    _        => { println("other"); }
}

# ========================================
# 8. CLASSES & INTERFACES
# ========================================
class Point {
    var x: f32;
    var y: f32;

    func new(x: f32, y: f32) -> @own Point { return Point { x: x, y: y }; }
    func dist(&self, other: &Point) -> f32 {
        var dx = this.x - other.x;
        var dy = this.y - other.y;
        return sqrt_f32(dx*dx + dy*dy);
    }
    func translate(&mut self, dx: f32, dy: f32) {
        this.x += dx;
        this.y += dy;
    }
    func to_str(&self) -> String {
        return "(" + f32_to_str(this.x) + ", " + f32_to_str(this.y) + ")";
    }
}

# Generics
class Stack[T] {
    var data: Vec[T];

    func new() -> @own Stack[T] { return Stack[T] { data: Vec.new() }; }
    func push(&mut self, v: T) { this.data.push(v); }
    func pop(&mut self) -> Option[T] { return this.data.pop(); }
    func peek(&self) -> Option[&T] { return this.data.get(this.data.len - 1); }
    func is_empty(&self) -> bool { return this.data.is_empty(); }
}

# Inheritance
class ColorPoint extends Point {
    var color: String;

    func new(x: f32, y: f32, c: String) -> @own ColorPoint {
        return ColorPoint { x: x, y: y, color: c };
    }
}

# Interface (trait-like)
interface Drawable {
    func draw(&self);
    func bounding_box(&self) -> (f32, f32, f32, f32);
}

# ========================================
# 9. AI-SPECIFIC SYNTAX
# ========================================

# Tensor literal
var t = tensor[[1.0, 2.0], [3.0, 4.0]];  # 2x2 f32 tensor

# Neural net layer annotation
@layer
class MyLayer {
    var weight: Parameter;
    func forward(&self, x: &Tensor) -> @own Tensor { return x.relu(); }
}

# Autodiff: mark tensor for gradient tracking
var x = Tensor.randn([100, 10]);
x.requires_grad = true;
var y = x.matmul(&weight).relu();
y.backward();  # Computes grad of all params

# SIMD kernel annotation
@simd(avx2)
func relu_f32(data: &mut [f32]) {
    for (var i = 0; i < data.len; i += 1) {
        if (data[i] < 0.0) { data[i] = 0.0; }
    }
}

# ========================================
# 10. QUANTUM SYNTAX
# ========================================

# Quantum circuit (builder pattern)
var qc = QuantumCircuit.new(3, 3);
qc.h(0).cnot(0, 1).cnot(1, 2).measure_all();

# Run simulation
var sim = QuantumSimulator.new(3);
var counts = sim.run(&qc);

# QFT on all qubits
var qubits = [0, 1, 2];
qc.qft(&qubits);

# ========================================
# 11. OS / UNSAFE OPERATIONS
# ========================================

# Unsafe block (explicit unsafe scope)
unsafe {
    var p = alloc_raw(4096);
    memset(p, 0, 4096);
    mmio_write32(p, 0xDEADBEEF);
    free_raw(p, 4096);
}

# Direct syscall
sys_write(1, "hello\n" as *u8, 6);

# Inline assembly (platform intrinsic calls)
unsafe {
    var mhartid = read_csr_mhartid();  # RISC-V: which core am I on?
}

# ========================================
# 12. BUILT-IN FUNCTIONS
# ========================================
# Math:      sqrt_f32, sqrt_f64, pow_f32, exp_f32, log_f32
#            sin_f64, cos_f64, tan_f64, atan2_f64
# Memory:    alloc, realloc, free, memcpy, memset, memcmp
# String:    int_to_str, f32_to_str, f64_to_str, str_to_int
# I/O:       print, println, eprintln
# Debug:     assert, panic, unreachable
# Thread:    rand_f32, rand_f64, randn_f32
# Casting:   sizeof[T](), alignof[T](), type_name[T]()
# Intrinsics:cpu_relax, memory_fence, read_fence, write_fence

# ========================================
# 13. ERROR HANDLING
# ========================================
# No exceptions — use Result[T, E]
func divide(a: f32, b: f32) -> Result[f32, String] {
    if (b == 0.0) { return Result.err_val(String.from("division by zero")); }
    return Result.ok_val(a / b);
}

# ? operator (propagate error)
func compute(x: f32) -> Result[f32, String] {
    var r = divide(x, 2.0)?;   # returns early if Err
    return Result.ok_val(r + 1.0);
}

# ========================================
# 14. MODULES & IMPORTS
# ========================================
# import "lib/ai/tensor";      # import tensor module
# import "lib/quantum/circuit"; # import quantum circuit
# import "lib/os/memory";

# Selective import
# from "lib/ai/nn" import Linear, Conv2D, Sequential;

# ========================================
# 15. TYPE ALIASES
# ========================================
# type Index = usize;
# type Byte = u8;
# type Float32 = f32;
# type Complex64 = Complex[f32];
# type Complex128 = Complex[f64];

# ========================================
# 16. COMPILE-TIME FEATURES
# ========================================
# comptime: run at compile time
comptime var ARCH: &str = "riscv64";  # resolved at compile time
comptime func is_debug() -> bool { return DEBUG_MODE; }

# Conditional compilation
#if (ARCH == "riscv64") { # RISC-V specific code }
#elif (ARCH == "x86_64") { # x86 specific code }
#else { # generic fallback }

# ========================================
# 17. ATTRIBUTES
# ========================================
# @simd(avx2, neon, rvv)  — vectorize with SIMD
# @nogc                    — disable GC in this function
# @inline                  — force inlining
# @cold                    — rarely called (optimize for size)
# @hot                     — frequently called (optimize for speed)
# @layer                   — marks as neural network layer
# @own                     — exclusive ownership annotation

# ========================================
# 18. CONTRACTS & VERIFICATION
# ========================================
# (Introduced in PR #4 — Rattle-inspired machine-checked contracts)
#
# Every Nux function may carry:
#   requires { ... }  — preconditions the CALLER must prove before calling
#   ensures  { ... }  — postconditions guaranteed when the function returns
# #[total] marks a function as total (terminates, covers every case).
#
# Proof obligations are discharged by tactics: auto (default), grind,
# induct, split. `nux verify` lists every unproved goal by file:line.
# Contracts refer to pure mathematical definitions in specs/ modules.
#
# Example:
# func at(data: &Vec[i32], n: usize) -> i32
# requires { n < data.len }
# ensures  { result == data.get(n) }
# {
#     return data.get(n);   # no runtime bounds check: caller proves it
# }

# ========================================
# 19. SELF-HOSTED TOOLCHAIN & VERIFIED NATIVE CODEGEN
# ========================================
#
# GOAL: Nux is fully self-sustaining. There is exactly one language in
# the entire system — the compiler, linker, package manager, stdlib,
# frameworks and proof checker are all written in Nux and build with
# themselves. No C, no Python, no LLVM, no foreign runtime.
#
# 19.1 The one-language pipeline
#
#   .nux source
#     -> frontend (nux_lex, nux_parse, nux_resolve, nux_typeck)  [in Nux]
#     -> nux_lower: typed MIR                                    [in Nux]
#     -> nux_backend: O3 register allocation, inlining, SIMD     [in Nux]
#     -> verified lowering: each backend pass must PROVE it
#        preserves program meaning (Section 18 contracts on the
#        compiler's own passes)                                 [in Nux]
#     -> native machine code (x86-64, ARM64, RISC-V)             [in Nux]
#     -> ELF/PE/Mach-O writer                                    [in Nux]
#
# Bootstrap, once, from any host:
#   $ nux self build        # compiles the compiler with the compiler
#   $ nux self test         # differential: old vs new compiler on test suite
#
# From then on the toolchain is built ONLY by itself.
#
# 19.2 Safety, borrowed from Rust and pushed further
#
# - Ownership & borrows (@own, &T, &mut T) are enforced in nux_typeck:
#   no use-after-move, no aliasing &mut, no data races (Section 5).
# - Bounds/index safety is discharged by PROOF, not runtime checks:
#   a verified `at()` has zero bounds-check cost (Section 18).
# - Integer overflow is a proof obligation in debug builds; wrapping
#   requires an explicit `wrapping_add` / `wrapping_mul`.
# - Unsafe is explicit and scoped: `unsafe { ... }` blocks and
#   `unsafe func` are the ONLY places raw pointers dereference, and
#   every unsafe block must carry an `assumes { ... }` contract that
#   the verifier checks at every call site reachable from safe code.
#
# 19.3 Speed, borrowed from assembly
#
# - Zero-cost abstractions: generics monomorphize, &str/&[T] are
#   pointer+length pairs, no boxing, no GC pause anywhere (@nogc).
# - @simd / @hot / @inline control codegen directly.
# - Direct syscalls and mmio from safe code via verified wrappers
#   (std/net, std/mem) — the syscall path is one `syscall` instruction.
# - Verified optimization: because every backend pass proves meaning
#   preservation, the optimizer can be as aggressive as it likes —
#   wrong optimizations fail the build instead of shipping bugs.
#
# 19.4 Standard library inventory (all pure Nux, all verified)
#
#   std/mem          allocator, raw memory, Vec
#   std/io           buffered I/O, println, files
#   std/string       UTF-8 strings, formatting
#   std/math         integer/float math, verified identities
#   std/hw           registers, mmio, hardware glue
#   std/fs           paths, directories, file metadata
#   std/gui          minimal window/event surface
#   std/ml           tensors, layers, autodiff
#   std/collections  HashMap, Deque (NEW — this PR)
#   std/net          TCP/UDP over raw syscalls (NEW — this PR)
#   std/json         parser + serializer, depth-guarded (NEW — this PR)
#   std/time         monotonic clock, DateTime, Timer (NEW — this PR)
#   std/sync         atomics, Mutex, Channel, Once (NEW — this PR)
#
# 19.5 Framework inventory
#
#   frameworks/vortex  green threads, router, HTTP server (existing)
#   frameworks/prism   widgets, layout, events (existing)
#   frameworks/nova    batteries-included app framework on vortex:
#                      routing + middleware + JSON + background jobs
#                      (NEW — this PR)
#
# 19.6 How it stays one language forever
#
# - Every new tool must be written in Nux to be accepted into the
#   repository. A feature that requires a foreign runtime is rejected
#   by design review.
# - The proof checker (AnTT-style kernel) is itself written in Nux and
#   verifies its own kernel: `nux verify self-check` proves the kernel
#   accepts exactly the goals its own semantics entail.
# - Machine-code verification: release builds carry `ensures`
#   contracts down to the final binary — the backend proves each
#   lowering step preserved the MIR's meaning, so what you verified
#   at source level is what the CPU executes.

# ========================================
# 20. SAFETY PROFILES
# ========================================
# A profile is the complete answer to "what is this binary allowed to do?".
# Declared per project in nux.toml, or per module with @[profile(P1)].
#
#   P0  pragmatic    Rust-level: no use-after-move, no data races, heap allowed
#   P1  flight       no heap, no GC, no dynamic dispatch, bounded stack and loops
#   P2  strict       MISRA-style: explicit arithmetic, no recursion, no float
#   P3  verifiable   SPARK-like: contracts mandatory, every public fn #[total]
#
# Profiles compose downward: a P3 module may be a dependency of a P1 module,
# never the other way round.

@[profile(P2)]
@[deterministic]
@[no_std]

# ========================================
# 20a. ENUMS
# ========================================
# A named set of constants. Members are compile-time values, not objects,
# so an enum costs nothing at run time: `Color.Green` lowers to a literal.
#
#   enum Color : u8 { Red, Green = 5, Blue }
#
#   func describe(c: Color) -> &str {
#       if (c == Color.Red) { return "red"; }
#       return "other";
#   }
#
# The rules:
#   * the underlying type is optional and defaults to i32;
#   * a member without a discriminant continues from the previous one, from 0;
#   * an explicit discriminant is honoured, which is what makes an enum usable
#     for a register value or a wire protocol constant;
#   * a trailing comma is accepted.
#
# Enums exist because the alternative is `const RED: u8 = 1;` repeated in a
# header, which is a set of numbers nobody can check for completeness.

# ========================================
# 20c. RANGE LOOPS
# ========================================
#   for (i in 0..count) { ... }
#
# A counted loop, and the two properties that make it safe to write:
#
#   1. the range is half-open, so `0..count` runs exactly `count` times and
#      `arr[i]` inside it can never be out of bounds by one;
#   2. the bound is evaluated once, before the loop, so a body that changes
#      `count` cannot change the trip count. That is the difference between a
#      bounded loop and a surprise, and it is what the WCET analysis needs.
#
# `for (x in collection)` remains the walk over a collection, which needs a
# length. The two forms are distinguished by the range expression, not by a
# keyword, because both are "for each element" to a reader.

# ========================================
# 20d. THE PRELUDE
# ========================================
# Four functions every program assumes, provided by `core/prelude`:
#
#   assert(condition, message)   stops with a fault when false
#   ensure(condition, message)   a postcondition the verifier could not prove
#   unreachable()                a claim that control cannot arrive
#   todo(what)                   a stub that says it is a stub
#
# They are library functions, not builtins, so the checker and the verifier do
# not need a special case for them. Three rules they keep:
#
#   * `assert` stays in release builds. An assertion that vanishes in release
#     is an assertion never tested where it matters.
#   * `unreachable` treats success as a fault: arriving there means an earlier
#     assumption was wrong, so it stops with evidence.
#   * `todo` names itself. A stub returning zero is a stub nobody notices.

# ========================================
# 20b. DOCUMENTATION COMMENTS
# ========================================
# `#` is the language's only comment character, so a run of `#` lines
# immediately above a declaration is that declaration's documentation:
#
#   # Adds two readings, saturating so the sum cannot overflow.
#   # The result is clamped to the type's range.
#   func add(a: i32, b: i32) -> i32 { return a +| b; }
#
# The rule the tooling implements: a `#` block belongs to the declaration
# that follows it, and a blank line, a divider or any other code ends it.
# `nux doc` reads exactly this association, which is why the documentation
# cannot drift from the code it describes.
#
# There is no separate doc-comment marker. A language with two comment
# characters has two ways to write the same thing, and one of them is always
# the one nobody documents.

# ========================================
# 21. ARITHMETIC STATES ITS OVERFLOW POLICY
# ========================================
# The policy is part of the operator, so it can never be implicit.
#
#   a + b     checked    — overflow is an error (build error in P2/P3, fault in P0/P1)
#   a +% b    wrapping   — legal, and visibly deliberate
#   a +| b    saturating — stops at the type bound
#   a +? b    checked    — returns Option[T], use with ?
#
# The same suffixes apply to - * / and <<. In P2 and above a bare + - * / on
# integers is a build error (NX0301), which is what MISRA rule 12.2 exists to
# enforce in C — except here the compiler enforces it.

var a: i32 = x +| y;        # saturating: the default for counters and commands
var b: u32 = c +% d;        # wrapping: checksums, hashes
var e: i32 = (f +? g)?;     # checked: propagate the failure

# ========================================
# 22. UNSAFE MUST STATE ITS ASSUMPTION
# ========================================
# Every unsafe block carries an id and a sentence. The id is what a safety case
# cites; the sentence is what a reviewer reads. `nux support bundle` lists every
# id in the binary — that list is the audit appendix.

unsafe assumes "HW-014: GPIO base 0x40020000 is mapped for the life of the boot"
{
    var reg: *u32 = 0x40020000;
    *reg = 1;
}

# Missing assumption  -> NX0401 (build error in P1 and above)
# Missing audit id    -> NX0402
# Duplicate id        -> NX0402 (one id, one claim)
# Una audited extern  -> NX0403 (mark it @[trusted] after review)

# ========================================
# 23. INDEXING HAS THREE FORMS
# ========================================
#
#   data[i]        bounds-checked (P0/P1), proof obligation (P2/P3)
#   data.at(i)     proven access — caller discharged i < len, no runtime check
#   data.get(i)    Option[T], never traps

func at(data: &[i32], i: usize) -> i32
    requires { i < data.len }
{
    return data.at(i);      # zero cost: the proof replaced the branch
}

# ========================================
# 24. FAULTS AND SAFE STATE
# ========================================
# A fault is not an exception: it cannot be ignored, it is matched in order, and
# the wildcard arm is mandatory. `safe_state` is the terminal state and must be
# #[total] and allocation-free — it runs when the heap may already be gone.

on fault {
    FaultKind.Watchdog      => { enter_safe_state(); },
    FaultKind.MemoryParity  => { recover_from_tmr(); },
    FaultKind.Brownout      => { persist_state(); hw::halt_forever(); },
    _                       => { enter_safe_state(); }
}

safe_state {
    actuators_zero();
    radio_transmit_beacon();
    while (true) { watchdog_kick(); }
}

# ========================================
# 25. ATTRIBUTES THAT REACH CODEGEN AND THE CHECKER
# ========================================
# @[entry]                      reset handler / image entry point
# @[interrupt(name = "TIM2")]   ISR, correct prologue and epilogue
# @[no_std]                     freestanding: no hosted runtime
# @[deterministic]              no heap, no unbounded loop, fixed stack
# @[stack(512)]                 per-function stack budget, checked on the call graph
# @[wcet(max_us = 40)]          worst-case budget, reported by `nux wcet`
# @[tmr]                        state replicated three times, majority-voted
# @[scrub(interval_ms = 1000)]  background memory scrub
# @[static_pool(1024)]          the only legal heap in P1-P3: a fixed arena
# @[no_init]                    section not zeroed at startup (survives reset)
# @[trusted]                    audited FFI boundary, requires an unsafe id
# @[pure]                       no side effects; required for contract helpers
# @[total]                      terminates on all inputs, covers every case
# @[unit("m/s")]                compile-time unit refinement on a numeric type

# ========================================
# 26. UNITS ARE CHECKED
# ========================================
# A unit mismatch is the most expensive bug in flight software, and in C it is
# invisible. Here it is a type error, erased before code generation.

@[unit("m/s")]
type Velocity = f32;

@[unit("Celsius")]
type Temperature = f32;

var v: Velocity = 3.0;
# var t: Temperature = v;      # ERROR: m/s is not Celsius

# ========================================
# 27. FAULT-TOLERANT STANDARD LIBRARY
# ========================================
# std/checked     checked, saturating and wrapping arithmetic; NonZero; Fix16;
#                 unit-tagged quantities; safe narrowing
# std/validate    range, rate-of-change, stuck-value and cross-channel voting
# std/bounded     StaticVec[T, N], RingBuffer[T, N], FixedMap[K, V, N],
#                 BoundedStr[N] — the container set with no heap
# std/contracts   runtime requires/ensures/assumes for P0/P1, compiled out in P3
# std/fault       fault kinds, watchdog policy, TMR voting, scrubbing,
#                 brownout-safe persistent state, recovery budget
# std/blackbox    CRC-protected event log that survives a reset
#
# Constraints the checker enforces on all of them: no allocation, no floating
# point in std/fault, every public function total or returning Result/Option.

# ========================================
# 28. NATIVE DIRECT-TO-METAL BUILD
# ========================================
# No engine, no bytecode, no interpreter, no GC on this path. Source becomes
# machine code plus a vector table, a startup stub and sections — the same job a
# C toolchain does, with the safety checks kept.
#
#   nux build main.nux --target nux/targets/cortex-m0.nuxg --emit elf|bin|hex
#
# A new chip is a new .nuxg descriptor, not a compiler change:
#
#   @hardware("cortex-m0")
#   @target(arch = "armv6m", entry = 0x00000000, flash_base = 0x00000000,
#           flash_size = 0x40000, ram_base = 0x20000000, ram_size = 0x8000,
#           stack_top = 0x20008000)
#
#   vector(1) as reset
#   vector(3) as hard_fault
#   register(0xE000ED28) as SCB_CFSR
#
# `nux build` refuses to emit an image that links any VM, JIT, interpreter or GC
# symbol: an engine in a flight image is the exact thing this path exists to
# prevent.

# ========================================
# 29. SUPPORT SYSTEM
# ========================================
# Diagnostic codes are stable and grouped:
#   NX01xx ownership   NX02xx determinism   NX03xx arithmetic  NX04xx unsafe
#   NX05xx hardware    NX06xx contracts     NX07xx resources
#
#   nux check --profile P2 --deny warnings     the CI gate
#   nux verify --strict                        no unproved obligations
#   nux support explain NX0301                 what a code means, offline
#   nux support bundle -o build.nxsb           everything needed to reproduce
#   nux support unsafe-report                  every assumption in the binary
#
# A bundle carries the tool version, target, profile, rule set, diagnostics,
# proof results, unsafe inventory, image footprint and the blackbox log. No
# telemetry, no network.

println("Nux v2.0 specification complete.");
