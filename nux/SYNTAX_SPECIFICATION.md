# Contracts & Verification — Rattle-inspired syntax for Nux v2.0
#
# Inspired by Anthropic's Rattle language (research preview, Dec 2026),
# this section adds machine-checkable function contracts to Nux.
# A contract states what must be true before a function runs and what
# the function guarantees when it returns. The compiler turns these
# statements into proof obligations; a program only compiles when every
# obligation is discharged.

# ========================================
# 18. CONTRACTS & VERIFICATION
# ========================================

# 18.1 requires / ensures clauses
#
# Every Nux function may carry two kinds of annotations:
#
#   requires { ... }  — preconditions the CALLER must prove before calling
#   ensures  { ... }  — postconditions guaranteed when the function returns
#
# Inside an ensures clause, `result` refers to the return value.
# Inside a requires clause, all named parameters are in scope.

func at(data: &Vec[i32], n: usize) -> i32
requires { n < data.len }
ensures  { result == data.get(n) }
{
    # NOTE: no bounds check here. The proof obligation `n < data.len`
    # is pushed to every caller, so the runtime check costs nothing.
    return data.get(n);
}

# 18.2 Totality annotation
#
# #[total] marks a function as total: it terminates for every possible
# input and covers every case (no panics, no unreachable branches).

#[total]
func max_i32(x: i32, y: i32) -> i32
ensures { result == specs.larger(x, y) }
{
    if (x < y) { return y; } else { return x; }
}

# 18.3 Proof obligations and tactics
#
# Every contract generates proof obligations checked at compile time.
# Run `nux verify` to list unproved obligations by name and line:
#
#     $ nux verify src/
#     src/math.nux:14:5 — unproved goal: `x + 1 <= 255` (overflow guard)
#
# Tactics available in proof mode:
#   auto    — default tactic; discharges routine arithmetic and memory goals
#   grind    — heavier algebraic hammer for nontrivial arithmetic
#   induct  — structural/numeric induction over the goal
#   split   — case split on a conditional to expose both branches
#
# If a goal is false, fix the code, not the proof.

# 18.4 Caller-side proofs
#
# Calling a function with a requires clause forces the caller to prove
# the precondition. For routine goals the default `auto` tactic is
# implicit; for harder goals attach a proof block to the call site:

func safe_get(v: &Vec[i32], i: usize) -> i32
requires { i < v.len }
{
    return at(v, i);   # caller proves `i < v.len`, so this call verifies
}

# 18.5 specs modules
#
# Contracts refer to mathematical definitions from a `specs` folder.
# These are pure functions outside normal execution, used only by the
# verifier:
#
#     # specs/larger.spnx
#     spec larger(x: i32, y: i32) -> i32 { if (x < y) { y } else { x } }
#
# Compiled artifacts of a verified crate:
#
#   src/       contracts and code
#   specs/     definitions the contracts refer to
#   proofs/    tactics discharging the harder obligations

# 18.6 Lexer/parser support (reference implementation)
#
# The reference lexer now emits KeywordRequires, KeywordEnsures,
# KeywordTotal, KeywordProof and KeywordAuto tokens.
# The parser AST gained requires_clause, ensures_clause, is_total and
# proof_obligations fields on ASTNode, plus a ContractClause node type.

println("Nux v2.0 specification — contracts & verification section complete.");
