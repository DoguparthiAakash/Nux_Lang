#!/bin/sh
# installers/uninstall.sh — remove a Nux installation
#
# A thin wrapper around the installer's own --uninstall, kept as a separate file because that is the name people look
# for. The work is done in one place, so there is one description of what "installed" means.

set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

exec "$here/install.sh" --uninstall "$@"
