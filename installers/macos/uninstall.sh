#!/bin/sh
# uninstall.sh — remove a Nux installation on macos
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "$here/install.sh" --uninstall "$@"
