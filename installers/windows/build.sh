#!/bin/sh
# installers/windows/build.sh — the Windows package
#
# A .zip, because that is what a Windows user can open without installing anything first. Inside it: the same payload, a
# PE launcher, and PowerShell scripts rather than shell scripts — a shell script pretending to handle PowerShell is a script
# that half-works on both.

set -eu
installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$installers_dir/lib.sh"

version="${1:-$(detect_version)}"
out="${2:-$dist_dir}"
mkdir -p "$out"

say "windows:"

stage="$stage_root/windows"
rm -rf "$stage"
stage_payload "$stage"
write_version_file "$stage" "$version" "windows-x86_64"

if sh "$installers_dir/launcher/build-launcher.sh" windows-x86_64 "$version" "$stage/bin/nux.exe"; then
    :
else
    warn "no Windows launcher could be built here (needs mingw-w64); the package will have no binary"
fi

cp "$installers_dir/windows/install.ps1" "$stage/install.ps1"
cp "$installers_dir/windows/uninstall.ps1" "$stage/uninstall.ps1"

# The .cmd wrappers are the entry point, because Windows will not run an unsigned .ps1 by default.
cp "$installers_dir/windows/install.cmd" "$stage/install.cmd"
cp "$installers_dir/windows/uninstall.cmd" "$stage/uninstall.cmd"

# The shell installer is kept for the case of somebody running this package under Git Bash or WSL, and it says so.
cp "$installers_dir/windows/install.sh" "$stage/install.sh" 2>/dev/null || true

make_zip "$stage" "nux-$version-windows-x86_64" "$out"
