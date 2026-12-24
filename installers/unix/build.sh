#!/bin/sh
# installers/unix/build.sh — the any POSIX system package
#
# Produces a .tar.gz.
#
# The payload is the same tree as every other platform — the standard library and the compiler sources are portable Nux —
# and what differs is the binary and the installer.

set -eu
installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$installers_dir/lib.sh"

version="${1:-$(detect_version)}"
out="${2:-$dist_dir}"
mkdir -p "$out"

say "unix:"

stage="$stage_root/unix"
rm -rf "$stage"
stage_payload "$stage"
write_version_file "$stage" "$version" "unix"

cp "$installers_dir/unix/install.sh" "$stage/install.sh"
cp "$installers_dir/unix/uninstall.sh" "$stage/uninstall.sh"
chmod 755 "$stage/install.sh" "$stage/uninstall.sh"

make_tarball "$stage" "nux-$version-unix" "$out"
