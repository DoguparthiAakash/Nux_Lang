#!/bin/sh
# installers/build.sh — build the Nux packages
#
#   installers/build.sh all                  # every platform
#   installers/build.sh linux macos          # the named ones
#   installers/build.sh windows --version 1.0.0
#
# The five packages differ in three ways and no more: the archive format, the architecture names, and which installer
# script the user runs. The payload is the same tree, because the standard library and the compiler sources are the same
# files on every platform — that is what a portable language means, and packaging that pretended otherwise would be
# packaging a different language per system.

set -eu

. "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/lib.sh"

# ─── Arguments ─────────────────────────────────────────────────────────────

targets=""
while [ $# -gt 0 ]; do
    case "$1" in
        --version)
            shift
            [ $# -gt 0 ] || die "--version needs a value"
            NUX_VERSION="$1"
            export NUX_VERSION
            ;;
        --out)
            shift
            [ $# -gt 0 ] || die "--out needs a value"
            dist_dir="$1"
            ;;
        -h|--help)
            sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            targets="$targets $1"
            ;;
    esac
    shift
done

[ -n "$targets" ] || targets=" all"

version=$(detect_version)
say "nux $version"
say ""

mkdir -p "$dist_dir"
rm -rf "$stage_root"
mkdir -p "$stage_root"

# ─── Builders ──────────────────────────────────────────────────────────────

build_linux() {
    say "linux:"
    stage="$stage_root/linux"
    stage_payload "$stage"
    write_version_file "$stage" "$version" "linux-x86_64"

    make_tarball "$stage" "nux-$version-linux-x86_64"

    # A Debian package would be the expected form on Debian and Ubuntu, and it needs dpkg-deb, which is not on every
    # build machine. Built when it is available and skipped with a warning when it is not, rather than failing the whole
    # build for one format.
    if command -v dpkg-deb >/dev/null 2>&1; then
        build_deb "$stage" "$version"
    else
        warn "dpkg-deb is not installed; skipping the .deb"
    fi
}

build_deb() {
    stage="$1"
    version="$2"
    deb_root="$stage_root/deb"

    rm -rf "$deb_root"
    mkdir -p "$deb_root/DEBIAN" "$deb_root/usr"

    cp -R "$stage/." "$deb_root/usr/"

    cat > "$deb_root/DEBIAN/control" <<EOF
Package: nux
Version: $version
Section: devel
Priority: optional
Architecture: amd64
Maintainer: Nux contributors
Description: Nux systems programming language
 A systems language for hardware you have to trust: no runtime, no GC,
 described hardware, and a standard library written in itself.
EOF

    # dpkg-deb refuses a control directory that is group-writable, and the build machine's umask decides that. Setting
    # the mode explicitly is the difference between a package that builds everywhere and one that builds on the
    # maintainer's laptop.
    # The control directory must not be group-writable, and a build machine with a setgid parent directory gives it the
    # bit whether the script asked for it or not.
    chmod g-s "$deb_root/DEBIAN" 2>/dev/null || true
    chmod 755 "$deb_root/DEBIAN" 2>/dev/null || true
    chmod 644 "$deb_root/DEBIAN/control" 2>/dev/null || true

    # A .deb is an optional format: dpkg-deb exists on Debian and Ubuntu and nowhere else. Failing the whole build
    # because one optional packager refused is worse than shipping the tarball, which is what every other system uses.
    if ( cd "$deb_root" && dpkg-deb --build . "$dist_dir/nux-$version-linux-x86_64.deb" >/dev/null 2>&1 ); then
        say "  $dist_dir/nux-$version-linux-x86_64.deb"
    else
        warn "dpkg-deb could not build the .deb; the tarball is unaffected"
    fi
}

build_macos() {
    say "macos:"
    stage="$stage_root/macos"
    stage_payload "$stage"
    write_version_file "$stage" "$version" "macos"

    # A universal name rather than an architecture: the payload is the same, and a user should not have to know whether
    # their shell reports arm64 or x86_64 to pick a download.
    make_tarball "$stage" "nux-$version-macos"
}

build_bsd() {
    say "bsd:"
    stage="$stage_root/bsd"
    stage_payload "$stage"
    write_version_file "$stage" "$version" "bsd-x86_64"

    make_tarball "$stage" "nux-$version-bsd-x86_64"
}

build_unix() {
    say "unix (generic POSIX):"
    stage="$stage_root/unix"
    stage_payload "$stage"
    write_version_file "$stage" "$version" "unix"

    # The generic package is for the systems not named above: Solaris, illumos, AIX, and whatever else has a POSIX shell.
    # It is the same tree, and the installer detects what it can.
    make_tarball "$stage" "nux-$version-unix"
}

build_windows() {
    say "windows:"
    stage="$stage_root/windows"
    stage_payload "$stage"
    write_version_file "$stage" "$version" "windows-x86_64"

    # The PowerShell installer is the one a Windows user will actually run, and it is a separate file rather than a
    # branch inside install.sh: a shell script pretending to handle PowerShell is a script that half-works on both.
    cp "$installers_dir/install.ps1" "$stage/install.ps1"
    cp "$installers_dir/uninstall.ps1" "$stage/uninstall.ps1"

    make_zip "$stage" "nux-$version-windows-x86_64"
}

# ─── Dispatch ──────────────────────────────────────────────────────────────

for target in $targets; do
    case "$target" in
        all)
            build_linux
            build_macos
            build_bsd
            build_unix
            build_windows
            ;;
        linux)   build_linux ;;
        macos|mac) build_macos ;;
        bsd)     build_bsd ;;
        unix)    build_unix ;;
        windows|win) build_windows ;;
        *)       die "unknown target: $target" ;;
    esac
done

say ""
say "checksums:"
write_checksums

say ""
say "done: $(ls -1 "$dist_dir" | wc -l | tr -d ' ') files in $dist_dir"
