#!/bin/sh
# uninstall.sh — remove a Nux installation on Linux
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "$here/install.sh" --uninstall "$@"
