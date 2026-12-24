#!/bin/sh
# install.sh — install Nux on Linux
#
#   ./install.sh                     # into ~/.nux
#   ./install.sh --prefix /usr/local # system-wide, which on Linux is where a toolchain belongs
#   ./install.sh --no-path
#   ./install.sh --uninstall
#
# Linux-specific behaviour, and the reason this is a separate script rather than a branch in a shared one:
#
#   * the default prefix is still the user's home, but a system prefix is the normal choice here and is offered first in the
#     message at the end;
#   * after installing into /usr/local, the script says `ldconfig` only if a shared library was installed — a static
#     launcher does not need it, and telling people to run it anyway teaches them to ignore the message;
#   * the launcher is static, so the script checks that it runs rather than checking for a dynamic loader.

set -eu
. "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/install-lib.sh"

package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
prefix="${NUX_PREFIX:-$HOME/.nux}"
add_to_path=1

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix) shift; prefix="$1" ;;
        --no-path) add_to_path=0 ;;
        --uninstall)
            remove_payload "$prefix"
            remove_path_line
            say "removed. The shell profile kept everything except the marker comment and the PATH line."
            exit 0
            ;;
        -h|--help) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
    shift
done

[ -f "$package_dir/VERSION" ] || die "this does not look like a Nux package (no VERSION file)"
version=$(sed -n 's/^version = //p' "$package_dir/VERSION")

say "installing nux $version into $prefix"
install_payload "$package_dir" "$prefix"

if [ -x "$prefix/bin/nux" ]; then
    # The launcher is static: if it runs at all, it runs on this system. Checking that is cheaper than a support ticket.
    if "$prefix/bin/nux" >/dev/null 2>&1; then
        say "  the launcher runs"
    else
        warn "the launcher did not run; this is a bug in the package, not in your system"
    fi
fi

[ "$add_to_path" -eq 1 ] && add_path_line "$prefix"

say ""
say "installed. Next:"
say "  $prefix/bin/nux                 # the launcher explains what to build"
say "  nux self build                  # once the seed is pinned"
say ""
say "for a system-wide install:  ./install.sh --prefix /usr/local"
