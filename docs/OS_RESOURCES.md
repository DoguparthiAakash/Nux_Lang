# OS resources in Nux

Nux programs run where the resources live. This is the library layer for
operating-system resources: the registry and service manager on Windows,
procfs and cgroups and the readiness poller and signals and systemd units
on Linux, bundles and property lists and launchd and Mach ports on macOS,
kqueue and rc.d on the BSDs, the WASI capability sandbox, interrupt lines
and memory-mapped devices on bare metal, and one generic OS object table
under all of the handle-based ones. `lib/std/scaffold.nux` is the front
door for programs: a blueprint declares what you build, which platforms it
targets, and which resources it claims, and validation refuses the
combinations that cannot work.

## The modules

| Module | Contents |
| --- | --- |
| `os.platform` | kernel name to Platform record: the capability matrix, path and executable conventions, config and service directories, the runtime one-byte backslash separator |
| `os.win` | registry hive model (five roots, typed values, tombstone deletes), PE image resources with the real RT_* numbers, service control manager states, fixed-capacity event log |
| `os.linux` | procfs key-value tables with the lexer's saturation rule, sysfs paths, cgroup v2 cpu.max / memory.max grammar, readiness poller with interest sets and a FIFO injected queue, signal mask and pending queue, systemd unit names and files |
| `os.mac` | bundle layout and the four required Info.plist keys, flat property-list dialect with XML escaping and exact round trips, launchd jobs, Mach port rights (send persists, send-once burns, receive destruction kills every name), extended attributes |
| `os.other` | kqueue event queues, rc.d services, WASI preopens with ENOTCAPABLE refusals, interrupt vector tables with deterministic fire order, MMIO block maps, the generic reference-counted OS handle table |
| `std.scaffold` | blueprints: validate() against the capability matrix, per-kind library composition (use_matrix), deterministic manifest text, project file tree per kind and target |

## The capability matrix is the contract

`os.platform` answers one question per platform and capability, in
`platform_has()`, and every other module is written against that answer.
Windows has a registry and a service manager and no plists; macOS has
plists and Mach ports and no registry; Linux has procfs, epoll-style
polling, cgroups and systemd; the BSDs have kqueue and rc.d; WASI grants
nothing by default; bare metal has MMIO. `std.scaffold` consumes the same
matrix, so "a registry resource needs a windows target" is not a
scaffold-local rule that can drift - it is the platform's own answer
enforced at blueprint validation time.

| Capability | windows | linux | macos | bsd | wasi | embedded |
| --- | --- | --- | --- | --- | --- | --- |
| registry | yes | - | - | - | - | - |
| property lists | - | - | yes | - | - | - |
| procfs | - | yes | - | - | - | - |
| Mach ports | - | - | yes | - | - | - |
| kqueue | - | - | - | yes | - | - |
| readiness polling | - | yes | - | - | - | - |
| service manager | yes | yes | - | yes | - | - |
| sockets | yes | yes | yes | yes | - | - |
| MMIO | - | yes | - | - | - | yes |
| windowing | yes | - | yes | - | - | - |

## What the models are, honestly

These modules are semantic models: the rules, the refusals, the state
machines and the text formats of each platform's resources, written in
Nux so they are testable everywhere the language runs. A registry hive
here behaves exactly like one on Windows as far as keys, values, limits,
overwrites and deletes go; it does not talk to an actual registry. The
FFI seam for the real syscalls is `lib/interop` (C ABI), and the bare
metal path is `lib/nuxstd/bare` and `boards/`. What the models buy is
that every program against these resources can be written, type-checked
and tested on any machine, with no kernel and no FFI in the test loop,
and the semantics it relied on are pinned by the suite.

## Two language facts the modules surface

Both are documented in the module headers because they shaped the APIs:

1. The lexer keeps string bytes verbatim - an escape sequence is skipped
   over but never decoded - so `"\n"` in source is the two raw bytes
   backslash and n, and a real newline byte cannot be spelled in any
   literal. `os.linux` proc_parse therefore treats both the real newline
   byte and the raw pair as record separators, which is what the
   language's own string semantics require.
2. A string literal cannot carry exactly one backslash or quote byte
   (a bare one ends the literal; the escape form carries two). The
   one-byte separator is built at runtime by slicing the two-byte
   literal: `os.platform` `windows_path_separator()`, `os.win`
   `reg_sep()`, `os.mac` `xml_quote()`. Callers never write a lone
   backslash or quote themselves.

## Building anything with a blueprint

```nux
import "std.scaffold";
import "os.platform";

# a cross-platform CLI tool
var b = Blueprint.init("tool", K_CLI);
var ignored = b.add_target(PL_LINUX);
ignored = b.add_target(PL_WINDOWS);
ignored = b.add_resource(R_FILE, "config.toml");
if (b.validate() == BP_OK) {
    # emit_manifest() is stable text; emit_tree() lists the files to
    # create: src/main.nux, Bonfort.toml, tests/smoke.nux, README.md,
    # res/tool.service for the linux target, res/app.rc for windows.
    var text = b.emit_manifest();
}
```

```nux
import "std.scaffold";

# a macos service with a plist and a Mach port
var s = Blueprint.init("nuxd", K_SERVICE);
var ignored = s.add_target(PL_MACOS);
ignored = s.add_resource(R_PLIST, "org.nuxlang.nuxd");
ignored = s.add_resource(R_MACH_PORT, "org.nuxlang.nuxd");
# validate() == BP_OK: emit_tree() has src/daemon.nux and res/Info.plist
```

The kinds cover CLI tools, GUI applications, system services, games, web
programs, embedded firmware and libraries. Each kind's `use_matrix()`
names the repository libraries that compose it: `game.grid`,
`game.window` and `physics.world` for games; `net.url`, `std.http` and
`std.json` for web; `std.log`, `std.tasks` and `std.config` for services;
`std.gui` for GUIs; `std.hw` and `nuxstd.bare` targets for firmware;
`std.testing` for libraries. Nux ships the parts; the blueprint is the
assembly order.

## Tests and benchmarks

`nux/compiler/tests/os_capability_test.nux` pins every module on its
defining cases and is registered in `tests.nux`. Each module also carries
self-tests returning a failure count, the same pattern as the other
capability modules. `benchmarks/bench_os.nux` measures the registry
set/get cycle, the poller inject/wait cycle, the plist round trip and the
handle table cycle, with an unmeasured correctness pass before each
measured one; the results ledger in `benchmarks/README.md` starts empty
for it, and a number without a machine name is wrong by definition.
