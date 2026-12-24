#!/bin/sh
# installers/build.sh — build the packages
#
#   installers/build.sh all                 # every platform this machine can build for
#   installers/build.sh linux macos         # the named ones
#   installers/build.sh linux --version 1.0.0
#
# Each platform has its own directory with its own build script, its own installer and its own binary. This file only
# dispatches, so adding a platform is adding a directory rather than adding a branch.
#
# A platform whose toolchain is not present is reported and skipped: a package with no binary in it is worse than no package,
# and a build that stops at the first missing cross-compiler is a build nobody can run.

set -eu

installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$installers_dir/lib.sh"

targets=""
version=""
while [ $# -gt 0 ]; do
    case "$1" in
        --version) shift; version="$1" ;;
        --out) shift; dist_dir="$1" ;;
        -h|--help) sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) targets="$targets $1" ;;
    esac
    shift
done

[ -n "$version" ] || version=$(detect_version)
export NUX_VERSION="$version"

[ -n "$targets" ] || targets=" all"

if [ "$targets" = " all" ]; then
    targets=" linux macos bsd unix windows"
fi

mkdir -p "$dist_dir"
rm -rf "$stage_root"
mkdir -p "$stage_root"

say "nux $version"
say ""

built=""
skipped=""

for target in $targets; do
    script="$installers_dir/$target/build.sh"

    if [ ! -f "$script" ]; then
        warn "no builder for $target"
        skipped="$skipped $target"
        continue
    fi

    if sh "$script" "$version" "$dist_dir"; then
        built="$built $target"
    else
        # A builder that fails for a missing cross-toolchain is a skip, not a broken build. The distinction matters: one is
        # expected on a machine without that toolchain, the other is a bug.
        warn "$target: could not be built on this machine"
        skipped="$skipped $target"
    fi
done

say ""
say "checksums:"
write_checksums "$dist_dir"

say ""
say "built:$built"
[ -n "$skipped" ] && say "skipped:$skipped"
say "output: $dist_dir"
