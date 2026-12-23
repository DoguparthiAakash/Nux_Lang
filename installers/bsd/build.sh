#!/bin/sh
# installers/bsd/build.sh — the FreeBSD, OpenBSD and NetBSD package
#
# Produces a .tar.gz (a .txz with the same content).
#
# The payload is the same tree as every other platform — the standard library and the compiler sources are portable Nux —
# and what differs is the binary and the installer.

set -eu
installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$installers_dir/lib.sh"

version="${1:-$(detect_version)}"
out="${2:-$dist_dir}"
mkdir -p "$out"

say "bsd:"

stage="$stage_root/bsd"
rm -rf "$stage"
stage_payload "$stage"
write_version_file "$stage" "$version" "bsd"

# The launcher for this platform, built from assembly. When the toolchain for this platform is not present the build says
# which one is missing rather than shipping a package with no binary in it.
if sh "$installers_dir/launcher/build-launcher.sh" freebsd-x86_64 "$version" "$stage/bin/nux"; then
    :
else
    warn "no bsd launcher could be built here; the package will have no binary"
fi

cp "$installers_dir/bsd/install.sh" "$stage/install.sh"
cp "$installers_dir/bsd/uninstall.sh" "$stage/uninstall.sh"
chmod 755 "$stage/install.sh" "$stage/uninstall.sh"

make_tarball "$stage" "nux-$version-bsd-x86_64" "$out"
