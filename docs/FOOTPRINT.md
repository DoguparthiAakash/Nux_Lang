# Footprint: what a Nux program costs, and how to make it smaller

The target this document is written against: **a program with a real feature set, on a part with 8 KB of RAM.**
That is not a nostalgic figure — it is what an ATmega328, an MSP430G2, and most Cortex-M0 sensor nodes actually
have, and it is where "runs on any hardware" stops being a slogan.

The approach is not "write small code and hope". It is: **measure the four numbers, declare a budget, and fail
the build when the budget is exceeded.**

## The four numbers

| Number | What it is | Why it is separate |
|---|---|---|
| **static RAM** | globals, statics, pools | known at link time; decides whether the part is viable at all |
| **stack** | the worst-case call chain | *not* the sum of frames — a program can have large frames and a small chain |
| **code** | flash | cheap on most parts, binding on the smallest |
| **per-function cost** | frame + code per function | the only number that tells you what to fix |

```nux
@[budget(ram = 8192, flash = 65536, stack = 1024)]
```

`nux_analysis/footprint.nux` measures, `nux check` compares, and the build fails with the overage named:

```
footprint: 9472 B RAM, 41216 B code — OVER BUDGET: RAM over by 1280 bytes;
```

## What the stack actually costs

The full stack is designed for a 64 KB-class part. On 8 KB you use the tiny subset, and the difference is not
cosmetic:

| Layer | Full (`lib/nuxstd/core`) | Tiny (`lib/nuxstd/tiny`) |
|---|---|---|
| console | buffered writer, line reader, `String` | polled UART, 12-byte scratch, no buffering |
| formatting | `core/fmt` — integers, hex, fixed point, padding | `put_u32`, `put_i32`, `put_hex32` |
| panic | message, frame walk, fault codes | one hex code, one line, halt |
| heap | first-fit allocator | none |
| static RAM | buffers sized by the caller | 12 bytes |

Nothing in the tiny path allocates, so it works before a heap exists — and on parts where one never will.

## The rules that keep a program small

These are enforced, not advised:

1. **No heap in P1 and above** (`NX0201`). A static pool is the alternative, and its size is a budget line.
2. **Bounded loops** (`NX0202`). An unbounded loop is an unbounded stack in the worst case.
3. **No recursion** (`NX0203`). Recursion makes the stack figure unbounded, and an unbounded figure cannot be
   checked against a budget.
4. **Explicit overflow policy** (`NX0301`). Checked arithmetic is smaller than the wrapping version on most
   cores, because a trap is one instruction and a fixup is not.
5. **Footprint budget** (`NX0704`, `NX0705`). Over budget is a build error.

## The trade the language makes

The reason a Nux program can be this small is that the language refuses the things that make programs big:

- **No runtime.** No interpreter, no GC, no reflection, no exceptions. The image is the program.
- **No hidden allocation.** Every buffer is declared by someone, so every byte of RAM appears in the budget.
- **No dynamic dispatch** in flight profiles. A vtable is data plus indirection; a generic is neither.
- **Fixed point, not floating point.** An FPU context save alone is 100+ bytes of stack on a Cortex-M4F — more
  than the whole tiny console.
- **Monomorphised generics are the one place code can grow quietly**, which is why `NX0705` names it: each
  instantiation is separate code, and a generic used with five types is five copies.

## What to do when the budget is blown

`footprint.suggestions()` produces these from the measurement, in order of how often they are the answer:

- **One oversized frame is usually the whole overage.** The report ranks frames, so look at the top of the list
  first — a 512-byte buffer in `main` is a 512-byte stack cost, and moving it to a static moves it to a
  different budget line rather than removing it.
- **A static pool accounts for a lot of RAM.** A profile that forbids the heap removes it entirely, and
  `@[static_pool(n)]` exists so the size is a decision rather than a guess.
- **Uncalled modules are the cheap flash win.** A section-GC pass removes them; the budget check makes sure
  nobody notices afterwards that they were needed.
- **Flatten the deepest chain.** The stack figure is the chain, not the sum, so the fix is depth.

## Honest status

- The measurement pass exists and its arithmetic is tested (`footprint_test.nux`).
- The instruction-size figure is an **average per architecture**, not a real encoding: the encoder lives in the
  assembler, and this pass runs before it. A budget check that claims exactness it does not have is worse than
  one that says "within 5%".
- The tiny modules exist and are small by construction; their exact size is a number the first real build will
  produce, and this document will be corrected by it rather than the other way round.
