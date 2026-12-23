#!/bin/sh
# install.sh — install the Windows package from a POSIX shell (WSL, Git Bash)
#
# This is not the Windows installer: it copies the tree into a POSIX prefix and leaves the .exe alone. Use install.ps1 for
# an actual Windows installation.

set -eu
package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$package_dir/install-lib.sh"

prefix="${NUX_PREFIX:-$HOME/.nux}"
say "this is the POSIX path, for WSL and Git Bash; use install.ps1 for a Windows installation"
install_payload "$package_dir" "$prefix"
add_path_line "$prefix"
