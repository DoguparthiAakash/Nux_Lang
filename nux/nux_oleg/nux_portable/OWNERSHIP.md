# Ownership and native compilation

Build the portable SDK with `cargo build --bin nux`. From this directory run
`cargo run --bin nux -- build-owned examples/owned.nux demo.exe`.
Run the resulting binary directly. Compilation requires rustc and a host
linker on PATH. Execution requires neither the SDK nor a garbage collector.

This experimental command translates a single typed Nux file into safe Rust
and uses rustc at optimization level 3. Existing commands are unchanged.
Diagnostics show translated names and columns on corresponding source lines.
Run `cargo test --test owned` to exercise the CLI.

Use `func main()`, typed parameters and optional return types after `->`.
Local `var` bindings are mutable and `const` bindings are immutable.
Integer literals and `int` are signed 64-bit. Float literals and `float`
are 64-bit. Numbers and booleans copy. Assignment, return and passing a
`string` by value transfer ownership. Use `.clone()` for an independent
copy. An owned string releases its allocation when dropped.

Use `&value` for shared access and `&mut value` for exclusive access.
Dereference with `*`. A borrow can end after its last use. References
cannot outlive their owner. See examples/owned.nux for function calls.

The subset includes blocks, if/else, while, arithmetic, comparisons and
single-value print/println. String methods include push_str, clear, len
(byte count), is_empty and clone. String literals allocate owned strings.
Classes, imports, VM services and manual memory operations are unsupported.
Expression precedence, overflow, type checking and lifetime inference follow
optimized Rust semantics. The SDK lexer supplies literal and comment syntax.
This backend does not yet compile the self-hosted compiler.
