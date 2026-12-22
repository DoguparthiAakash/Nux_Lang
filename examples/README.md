# Examples

Small programs that show one thing each. Every one of them runs in the interpreter, so
you can try the language without a target, an image or a board:

```bash
nux run examples/hello.nux
```

| File | What it shows |
|---|---|
| `hello.nux` | the smallest complete program: one function, one print |
| `fizzbuzz.nux` | a loop, ordered conditions, integer remainder, output |
| `fib.nux` | a bounded loop, checked arithmetic, a contract the verifier can check |
| `safety.nux` | the four distinguishing features in 80 lines: overflow policy, contract, justified `unsafe`, a defined safe state |
| `baremetal_firmware.nux` | a complete firmware: startup, vector table, ISR, register fields, watchdog |
| `train_model.nux` | the data stack end to end: describe, split, train a tree, print its rules, evaluate |
| `baremetal_blink.nux` (in `nux/examples/`) | entry point, MMIO with read-back, a real watchdog |
| `flight_sensor_loop.nux` (in `nux/examples/`) | validated input, TMR state, fault handling, safe state |

To go from running to building:

```bash
nux check examples/fib.nux --profile P2 --deny warnings
nux build examples/hello.nux --target nux/targets/riscv32-virt.nuxg --emit elf
```
