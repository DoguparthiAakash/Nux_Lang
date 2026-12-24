# Porting Nux to a New Chip

The claim this guide exists to make good on: **a new board is a descriptor and, at
most, one driver library — not a compiler change.** Here is the whole procedure,
in the order that gets you a blinking LED fastest.

Budget an afternoon. The first hour is the descriptor, the second is the UART, the
rest is debugging the thing you assumed about the board.

---

## 0. What you need before you start

- The datasheet sections for: memory map, reset vector, clock tree, one GPIO port,
  one UART.
- The reset value of the stack pointer and the address of `Reset_Handler` (usually
  the first entry of the vector table).
- Flash and RAM base addresses and sizes. If the numbers in the datasheet are
  ambiguous, stop here and resolve them — every later step depends on them.

---

## 1. Write the descriptor (`nux/targets/<chip>.nuxg`)

```nux
@hardware("stm32f030")
@target(arch = "armv6m",
        entry = 0x08000000,        # reset handler address
        flash_base = 0x08000000, flash_size = 0x10000,
        ram_base = 0x20000000,   ram_size = 0x2000,
        stack_top = 0x20002000,  clock_hz = 48000000)

vector(1) as reset
vector(3) as hard_fault
vector(16) as irq0
vector(255) as nux_default_fault

register(0x48000000) as GPIOA_BASE
register(0x48000014) as GPIOA_ODR
register(0x40013800) as USART1_BASE
```

`nux build` validates the descriptor before emitting anything: an entry point
outside flash, a stack top outside RAM or a pointer width that does not match the
architecture is a usage error (exit 2), not a mysterious crash on the board.

**Do not copy a descriptor from a similar chip.** Two parts in the same family
routinely differ in flash size, and the difference shows up as an image that
boots on the bench and not in the unit.

---

## 2. First build: prove the image is sane

```bash
nux build blink.nux --target nux/targets/stm32f030.nuxg --emit elf
```

Check, in this order:

1. **Exit code 0.** A check failure (1) or a budget failure (4) is a real answer,
   not a nuisance — fix the code, do not look for a flag.
2. **Image size** reported against `flash_size`. If it is within a few hundred
   bytes of the limit, you have a problem to solve now, not later.
3. **Stack figure** from the same command. It is the worst-case chain, computed
   from frames and spill areas, not a guess.
4. **No engine symbols.** `nux build` already refuses an image that links a VM,
   JIT, interpreter or GC symbol. If you see that error, something is wrong with
   the target's `arch` string, not with your program.

---

## 3. Bring up the UART

A board with no output is a board you cannot debug. Before the LED, before the
timer, get one character out.

```nux
@[entry]
func main() -> never {
    var uart = Uart.new(USART1_BASE, 100000);
    var ignored = uart.write_byte(65);   # 'A'
    while (true) { }
}
```

If nothing appears:

| Symptom | Usual cause |
|---|---|
| Nothing at all | clock not enabled for the peripheral (check the RCC register) |
| Garbage characters | baud rate divisor wrong — recompute from the real core clock, not the nominal one |
| One character then silence | TX ring buffer full; `write_byte` returned `Err(BUS_TIMEOUT)` and nobody checked |
| Works on the bench, not in the unit | ground reference or a missing level shifter |

This is the point where most ports stall, and it is a hardware problem, not a Nux
problem. Get it working before writing any application code.

---

## 4. Declare the profile and make the first safety claim

```nux
@[profile(P1)]
@[no_std]
```

Then:

```bash
nux check blink.nux --profile P1 --deny warnings
nux verify blink.nux --strict
```

The first run will almost certainly fail. That is the tool working: `P1` forbids
the heap, unbounded loops and unjustified `unsafe` blocks, and a first draft
usually has all three. Fixing them now is far cheaper than discovering them in
integration.

---

## 5. Port the drivers you actually need

Each driver follows the same shape, which is why `std/bus` exists:

1. Register addresses from the datasheet, as constants — never inline magic numbers.
2. Every wait is a bounded loop. There is no `while (busy)` in a flight driver.
3. Every register write that matters is followed by a read-back
   (`hw::write_verify`), and the `Result` is handled.
4. Every function returns `Result` or is `#[total]`.
5. No floating point in the driver, and no allocation.

The I2C driver in `std/bus.nux` is the reference implementation: about 150 lines
including bus recovery, and it works on any chip whose block exposes
start/stop/read/write.

---

## 6. Prove the timing

```bash
nux stack blink.nux --profile P1
nux wcet  blink.nux --clock 48000000
```

- `stack` gives the worst-case chain, with the chain written out. If it exceeds
  the profile budget, the build fails (exit 4).
- `wcet` gives the static instruction-count bound. It assumes caches are off and
  there is no branch prediction — which is how you should be running anyway on
  this class of part.

If `wcet` reports an unbounded loop, the loop needs `@[loop_bound(n)]` or a
`std/bounded` container. There is no third option, and "it usually terminates" is
not one either.

---

## 7. Run the fault suite on the real board

```bash
nux build nux/compiler/tests/fault_injection_test.nux --target <chip>.nuxg --emit hex
```

The suite flips bits in replicated state, freezes a sensor, kills a bus and sags
the supply, then asserts the system reaches safe state each time. On the bench
that is a formality; in the unit it is the difference between a reset with an
explanation and a reset with none.

---

## 8. Package the evidence

```bash
nux support bundle -o <chip>-<date>.nxsb
```

The bundle contains the tool version, target descriptor, profile, rule set,
diagnostics, proof results, unsafe-id inventory, image footprint and the blackbox
log. Attach it to the release. It is the artefact a reviewer asks for, produced
automatically rather than reconstructed from memory.

---

## Checklist

- [ ] descriptor validated, entry and stack inside their regions
- [ ] image fits flash and RAM with margin
- [ ] UART output works
- [ ] `nux check --deny warnings` clean at the target profile
- [ ] `nux verify --strict` clean
- [ ] stack and WCET inside budget
- [ ] fault suite passes on hardware
- [ ] support bundle attached to the release
- [ ] every `unsafe` block has an id and a sentence a reviewer can check

---

## Things that are genuinely hard

Worth saying plainly, because a guide that only lists the easy steps wastes your
weekend:

1. **Clock trees.** Getting the peripheral clock right is usually the hardest part
   of a port, and it is entirely chip-specific.
2. **Errata.** The errata sheet matters more than the datasheet. Read it before
   you trust any peripheral.
3. **Instruction selection for a new architecture.** If the chip is not
   riscv32/riscv64/armv6m/armv7m, you need a new `isel_<arch>.nux`. That is the one
   case where a port is a compiler change, and it is why those four are the
   supported set.
