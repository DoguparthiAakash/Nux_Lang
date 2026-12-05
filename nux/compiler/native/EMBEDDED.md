# Nux Preview 12

## Standalone firmware

From the native examples directory run

```powershell
nux boards
nux firmware boot.nux boot.bin --board stm32f407vg
nux firmware embedded.nux tests.elf --board stm32f103c8
```

The Windows SDK runs LLVM and LLD directly. Firmware always uses
--tiny. No OS, allocator, Nuxe engine, C runtime, external assembler
or C startup file is linked. The linker rejects unresolved symbols.
cortex_runtime.nux implements compiler-generated memset, memcpy and
memmove. Unreferenced support sections are discarded.

| Board profile | CPU | Internal flash at 0x08000000 | Main SRAM at 0x20000000 |
| --- | --- | --- | --- |
| stm32f407vg | Cortex-M4 | 1 MiB | 128 KiB |
| stm32f401re | Cortex-M4 | 512 KiB | 96 KiB |
| stm32f103c8 | Cortex-M3 | 64 KiB | 20 KiB |

These profiles assume reset from internal flash, no bootloader offset
and the listed memory geometry. The initial stack pointer is the
top of main SRAM. The vector table uses 59 entries on F103, 98 on F407 and 101 on F401.
The first SRAM word is reserved for terminal status. On normal
completion it is 0, on a failed check 1 and on a default exception 2.
The CPU then spins. The value before termination is unspecified.
The demo also writes 0x1256 and 175 at SRAM offsets 4 and 8.

The firmware command builds files only. It never connects to a board.
No clock, MPU, FPU, watchdog, interrupt driver, peripheral or writable
global initialization is supplied. Use integer arithmetic. Operations
that need unavailable compiler helpers fail at link time. The default
exception handler needs functional RAM and a valid stack. There is no
stack limit enforcement, peripheral simulation or fault recovery.
Validate the memory map and startup requirements on actual hardware.
Other targets still require board-specific ports.

## Libraries

| Import | Operations |
| --- | --- |
| memory | Checked array copy, overlap-safe move, fill, equality, bounded strnlen, ASCII and u32 decimal parsing |
| mmio | Masked register update and bounded polling on Cortex-M |
| queue | Single-threaded fixed-capacity FIFO with explicit head and count |
| store | Fixed-capacity RAM key/value table with nonzero u32 keys |
| inference | Int8 dense score, saturating quantization, argmax and online binary perceptron training |
| service | Capped exponential backoff, wrapping timer deadlines and retryable HTTP status classification |

A mutable call can occupy a complete assignment or initializer.
For example, let saved = store_put(keys,values,7,as_i32(42)).
See embedded.nux for tests and concrete types. The RAM store requires
equal-length arrays, initially zero keys, and is neither persistent
nor synchronized. Check status values before consuming results.

volatile_read8/16/32 and volatile_write8/16/32 use absolute u32
addresses. Null and misaligned addresses fail. Other addresses are
unchecked. Volatile access does not imply atomicity, barriers, or
device permissions. Do not use reg_update for write-one-to-clear
registers. A polling count bounds attempts but cannot time out a
stalled bus. These primitives are unavailable on desktop and Nuxe.

## Local web service and SQLite

```powershell
nux serve predict.nux 8080 history.db
```

Open the printed loopback address. Omit the database argument for
stateless operation. Use a dedicated database file. Ctrl+C stops the
listener. A service exports predict(x: i32) -> i32 and must compile
under --tiny. The demonstration weights are illustrative only.

| Request | Result |
| --- | --- |
| GET / | Browser interface |
| GET /health | Listener status |
| POST /predict?x=12 | JSON prediction, optionally persisted |
| GET /history | Latest 32 successful records, newest first |

Use HTTP/1.1, Host 127.0.0.1 followed by the configured port,
an empty body and X-Nux-Client set to 1 for predictions and history.
The dashboard sends these headers automatically. Input is a signed
32-bit decimal integer. The service uses Windows sockets and the
operating system's winsqlite3.dll, with bound SQL parameters.
The database retains all successful inserts. There is no retention
policy, transaction API, migration manager or general Nux SQL driver.

This is a single-client development server for trusted local users
and trusted Nux code. It has no TLS or authentication. The per-call
worker process has a two-second timeout and isolates application
exit from the listener. It has the current user's permissions.
A dropped connection may follow a committed insert. Do not expose
the listener through a proxy or use it for sensitive data.

## Verification

test-firmware.py boots all three raw images from their vector tables with
dirty SRAM, executes library tests, and checks termination paths,
alignment, large arrays and unresolved ELF symbols. test-service.py
checks HTTP responses, SQLite persistence, worker failure and timeout.
Python and Unicorn are development test tools only. No physical
hardware qualification or production-service certification is claimed.
