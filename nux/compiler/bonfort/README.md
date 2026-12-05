# Bonfort and Nuxe v1

Windows x64 Preview 8 uses native Bonfort and Nuxe executables. See the [Windows guide](../native/WINDOWS.md). Python, Tk and wheel instructions below apply only to older hosts or optional tests.

Bonfort manages Nux projects. Native executables are the default. The
optional Nuxe framework builds a single portable application for hosts
with the Nuxe engine. The original cli.nux and manifest.nux are early
design sketches. The working manager and host are Python programs.

## First project on Windows

Use Python 3.11 or newer, Nux Native Preview 7 and LLVM with the
WebAssembly target and wasm-ld. From the native preview directory run

```powershell
$bonfort = (Resolve-Path .\bonfort.cmd).Path
& $bonfort new orbit --window
cd orbit
& $bonfort env
& $bonfort run
& $bonfort build --tiny
```

Distribute target/orbit.nuxe. The window template draws a moving
perspective wireframe and pauses while the button is held. Use
--nuxe for a portable console project, --lib for a reusable library,
or no flag for a native executable. Add nuxe to convert a native
project to a portable console project.

| Command | Behavior |
| --- | --- |
| new NAME | Create a new directory without overwriting an existing project |
| list | List bundled libraries |
| add stats | Declare a bundled dependency and refresh the lock |
| add tools --path ../tools | Declare a local library project |
| remove stats | Remove a direct dependency and refresh the lock |
| tree | Show resolved modules, dependency edges, versions and hashes |
| lock | Accept dependency changes after review |
| env | Create .bonfort/venv and install pinned Wasmtime for apps |
| env --wheels PATH | Use a local wheel directory without networking |
| build | Compile into target, or check a library |
| run | Build and execute, optionally --headless for one window frame |
| test | Execute tests/*.nux programs with a main function, headless for apps |

Build, run and test accept --tiny. The project environment is selected
automatically. Building alone needs no Python packages. Only env uses
pip. Library resolution is offline. Override NUX_COMPILER and
NUX_LLVM_BIN to select a compatible toolchain.

See the [Preview workflow](../native/README.md#preview-7-workflow) for check, inspect, doctor, fix, fmt and test filters.

## Project files

```toml
[package]
name = "viewer"
version = "0.1.0"
kind = "app"

[dependencies]
nuxe = "1.0.0"
wireframe = "1.0.0"

[nuxe]
mode = "window"
width = 640
height = 400
```

Source lives in src/main.nux or src/lib.nux. Declare a module before
importing it with use. Commit Bonfort.toml and Bonfort.lock. The lock
records exact versions, relative sources, edges and SHA-256 hashes of
normalized module content. Builds reject missing or changed locks and
compile isolated temporary snapshots of the verified sources. Refreshing
dependencies rewrites the manifest and drops comments. Review the full
lock diff. Dependency names share one scope. Remote registries, version
ranges, multiple versions of a module and build scripts are unsupported.
The lock does not pin LLVM, Python or the compiler binary.

## Running a distributed app

Install the optional engine wheel in a Python environment on each host.
It installs the nuxe command and the matching platform Wasmtime package.
Window apps also need Tk and a graphical display.

```
python -m pip install nux_nuxe_engine-0.1.0-py3-none-any.whl
nuxe orbit.nuxe
nuxe orbit.nuxe --inspect
```

Alternatively install wasmtime==51.0.0 and run python nuxe.py orbit.nuxe.
No Nux compiler, LLVM, Rust or C toolchain is needed at execution time.
On Windows the native folder also offers nuxe.cmd. OS file associations
are optional and are not modified automatically.

## Libraries

| Module | APIs |
| --- | --- |
| geometry | Vec2 arithmetic, rotation, interpolation, distance, reflection, disk collision |
| spatial | Vec3 arithmetic, cross products, face normals, camera coordinates, projection |
| palette | RGB packing, channel extraction and color blending |
| animation | lerp, smoothstep and ping_pong |
| nuxe | clear, line, rect, circle, app_text, dimensions, input, frame, recall, remember, animate |
| canvas | Triangle outlines and a held-state button |
| wireframe | Perspective edge3 and face3, skipping edges behind the camera |
| algorithms | Stable insertion sort and lower_bound on sorted arrays |
| random | Seeded xorshift32 and conversion to a fraction, for simulations only |

The other bundled modules are math, ai, graphics, system, integrity,
stats, signal and binary. See window.nux and framework/*.nux for
signatures. The renderer uses Tk canvas primitives. It has no GPU,
texture, audio, asset or native widget subsystem.

Each animated frame reruns main with fresh guest memory. Call animate()
to request another frame. Persist up to 256 signed 32-bit values with
remember and recall. Coordinates are pixels from the upper left.
Colors are 0xRRGGBB. key_down takes a Tk keysym number.
trunc, floor and ceil return floats. Use as_i32(trunc(x)) for pixels.

## Bundle and host contract

The byte layout is an eight-byte magic (4e 55 58 45 01 0d 0a 1a),
a 32-byte SHA-256 digest of the remaining bytes, a little-endian u32
metadata length, UTF-8 JSON metadata, and a WebAssembly 1 binary.
The payload exports memory, __heap_base and nux_start. Wasmtime compiles
it for the current CPU. The host supplies only named env imports for
output, exit, allocation, and window operations. No WASI or host
filesystem, network or process API is exposed.

Limits include 16 MiB per bundle, 32 MiB guest linear memory,
20 million fuel units and 10,000 drawing commands per frame.
--tiny restricts guest allocations. The desktop engine has its own
memory costs and is unsuitable for bare-metal devices.

Checksums detect damage but do not authenticate publishers. Use trusted
apps only. Resource limits do not bound all host or compilation costs.
Windows x64 was tested with Tk. Debian x64 under WSL was tested headlessly.
Other hosts need a supported Wasmtime build and remain unverified.

Run test_bonfort.py with the engine Python for integration tests.
Run test_engine.py with the window bundle and optional --desktop to
exercise rendering, interaction, damaged bundles and execution limits.
