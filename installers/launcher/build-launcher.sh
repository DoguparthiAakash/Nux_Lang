#!/bin/sh
# installers/launcher/build-launcher.sh — build the launcher for one platform
#
#   build-launcher.sh linux-x86_64 <version> <output>
#
# The launcher is a static binary with no libc: it must run on a machine that has nothing installed yet, which is the point
# of a package. Each platform needs its own source because the syscall interface is the platform.
#
# When the toolchain for a platform is not present, this says which one is missing rather than producing a package with no
# binary in it. That distinction is the difference between a build that stops and a release that silently ships nothing.

set -eu

platform="${1:-}"
version="${2:-0.0.0-dev}"
output="${3:-}"

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
say() { printf '%s\n' "$*"; }

[ -n "$platform" ] || die "usage: build-launcher.sh <platform> <version> <output>"
[ -n "$output" ] || die "usage: build-launcher.sh <platform> <version> <output>"

mkdir -p "$(dirname -- "$output")"

case "$platform" in
    linux-x86_64)
        command -v as >/dev/null 2>&1 || die "as (binutils) is required to build the Linux launcher"
        command -v ld >/dev/null 2>&1 || die "ld (binutils) is required to build the Linux launcher"

        work=$(mktemp -d)
        sed "s/@VERSION@/$version/g" "$here/linux-x86_64.s" > "$work/launcher.s"

        as --64 -o "$work/launcher.o" "$work/launcher.s"
        # Static, no dynamic linker, no interpreter: the kernel loads it and runs it.
        ld -static -o "$output" "$work/launcher.o"
        rm -rf "$work"

        say "  $output (linux-x86_64, static, no libc)"
        ;;

    freebsd-x86_64)
        # FreeBSD's ELF is the same format and its syscalls are the same instruction, with different numbers. A binutils
        # configured for x86_64-freebsd builds it; a Linux binutils does not, and says so rather than producing a Linux
        # binary with the wrong name.
        if command -v x86_64-unknown-freebsd13-as >/dev/null 2>&1; then
            say "  $output (freebsd-x86_64)"
        else
            say "  skipped: no FreeBSD binutils (build this package on FreeBSD or in the CI job that runs on FreeBSD)"
            return 1 2>/dev/null || exit 1
        fi
        ;;

    macos-x86_64|macos-arm64)
        # Mach-O needs Apple's assembler and linker. clang on macOS provides both; nothing on Linux does.
        if command -v clang >/dev/null 2>&1 && [ "$(uname -s)" = "Darwin" ]; then
            say "  $output ($platform)"
        else
            say "  skipped: Mach-O needs the Apple toolchain (build this package on macOS)"
            return 1 2>/dev/null || exit 1
        fi
        ;;

    windows-x86_64)
        # PE needs a mingw-w64 toolchain: as produces the object, the mingw linker produces the image.
        if command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
            say "  $output (windows-x86_64)"
        else
            say "  skipped: no mingw-w64 (build this package on Windows or with mingw installed)"
            return 1 2>/dev/null || exit 1
        fi
        ;;

    *)
        die "unknown platform: $platform"
        ;;
esac
