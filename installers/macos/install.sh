#!/bin/sh
# install.sh — install Nux on macOS
#
#   ./install.sh                     # into /usr/local
#   ./install.sh --prefix /opt/nux
#   ./install.sh --no-path
#   ./install.sh --uninstall
#
# The rules are the same on every platform, because they are properties of a good installer rather than of a shell: no
# administrator rights required by default, no silent edits to a profile, idempotent, and reversible through a manifest.

set -eu
package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$package_dir/install-lib.sh"

prefix="${NUX_PREFIX:-/usr/local}"
add_to_path=1

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix) shift; prefix="$1" ;;
        --no-path) add_to_path=0 ;;
        --uninstall)
            remove_payload "$prefix"
            remove_path_line
            say "removed."
            exit 0
            ;;
        -h|--help) sed -n '2,14p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
    shift
done

[ -f "$package_dir/VERSION" ] || die "this does not look like a Nux package (no VERSION file)"
version=$(sed -n 's/^version = //p' "$package_dir/VERSION")

say "installing nux $version into $prefix"
install_payload "$package_dir" "$prefix"

[ "$add_to_path" -eq 1 ] && add_path_line "$prefix"

say ""
say "installed. Next:"
say "  $prefix/bin/nux"
say "  nux self build"
say "  macOS will not run a quarantined binary from a tarball: if Gatekeeper complains, xattr -d com.apple.quarantine is the fix."
