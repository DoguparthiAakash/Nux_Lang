# Nux Preview 11 builders

A builder is a Nux program that reads a tree of files and writes one
artifact. Bonfort builds it as a native module. Only an explicit
builder invocation runs it. Dependency installation never runs hooks.

## Start a project

From a folder containing an assets directory run

```powershell
nux new assetpack --builder
cd assetpack
nux check
nux build
nux builder ..\assets ..\assets.zip
```

The starter uses archive. Edit src/main.nux to change the output
format. Use bonfort add builder to import the lower-level interface
directly. Declare local libraries with bonfort add NAME --path DIR.
Bonfort snapshots dependencies and rejects stale locks. Build writes
a DLL to target. Running the builder recompiles the locked project
and publishes the artifact only after a successful worker exit.

For a standalone script use nux builder script.nux INPUT NEW_OUTPUT.
For a ZIP use nux pack INPUT NEW.zip. Place the output outside the
input directory. The parent must exist and the output must be new.
Standalone scripts use bundled libraries without a project lock.

## Example

```nux
use builder;
export func build() -> i32 {
    for i in 0..file_count() {
        emit_name(i);
        emit8(10);
    }
    return 0;
}
```

The result is a UTF-8 file catalog. Zero signals success. A nonzero
return, failed check or I/O error prevents publication.

| API | Behavior |
| --- | --- |
| file_count, file_size, name_size | Count and byte lengths as u32 |
| name_byte, emit_name | Read or write the relative UTF-8 path |
| load_file, read_word, emit_file | Load one file, read a zero-padded little-endian u64 at a byte offset, or write it all |
| emit8, emit16, emit32, emit64 | Write unsigned little-endian values |
| position | Number of output bytes |
| save_tag, file_tag | One u64 scratch value per input file |

## Format and trust

The Nux archive library computes CRC-32 and writes ZIP32 local
records, central directory and footer. It stores files without
compression, uses UTF-8 slash-separated paths, sorts by name and
fixes timestamps to 1980-01-01. It omits empty directories and
rejects empty archives. It does not preserve attributes or implement
ZIP64, encryption or signing.

The Windows C++ adapter enumerates paths, performs file I/O, invokes
the compiler and loads the Nux module in a worker. It rejects reparse
points, case collisions, existing output files and output inside
the source tree. The limits are 65,534 files, 128 MiB per file and
less than 4 GiB of output. Inputs must remain unchanged during a build.
All files, including hidden files, are included. Stage only files
you intend to distribute.

Only run trusted builders on trusted input trees. The worker has
the current user's permissions and is not a security sandbox.
The builder source compiles with the bundled SDK. Rebuilding the
Windows adapter or full compiler still requires C++ Build Tools.
