#!/bin/sh
# install-linux.sh — Nux_Lang installer for Linux (glibc, x86_64 / aarch64 / riscv64)
#
# Installs the nux toolchain to /usr/local (or $NUX_PREFIX).
# Deterministic layout:
#   $NUX_PREFIX/bin/nuxc        compiler driver
#   $NUX_PREFIX/bin/nux         repl
#   $NUX_PREFIX/lib/nux/std/    standard library (.nux sources)
#   $NUX_PREFIX/share/nux/      docs, licenses
#
# Usage:
#   sudo ./install-linux.sh              # install from ./build
#   sudo ./install-linux.sh --prefix /opt/nux
#   ./install-linux.sh --uninstall
set -eu

PREFIX="${NUX_PREFIX:-/usr/local}"
SRC_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$SRC_DIR/build"

while [ $# -gt 0 ]; do
  case "$1" in
    --prefix) PREFIX="$2"; shift 2 ;;
    --uninstall) UNINSTALL=1; shift ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
done

if [ "${UNINSTALL:-0}" = "1" ]; then
  rm -f "$PREFIX/bin/nuxc" "$PREFIX/bin/nux"
  rm -rf "$PREFIX/lib/nux" "$PREFIX/share/nux"
  echo "Nux_Lang removed from $PREFIX"
  exit 0
fi

echo "== Nux_Lang Linux installer =="
echo "prefix:  $PREFIX"
echo "source:  $BUILD_DIR"

# Verify the built binaries exist (build.sh produces them).
if [ ! -x "$BUILD_DIR/nuxc" ]; then
  echo "error: $BUILD_DIR/nuxc not found. Run ./build.sh first." >&2
  exit 1
fi

mkdir -p "$PREFIX/bin" "$PREFIX/lib/nux/std" "$PREFIX/share/nux"
install -m 0755 "$BUILD_DIR/nuxc" "$PREFIX/bin/nuxc"
[ -x "$BUILD_DIR/nux" ] && install -m 0755 "$BUILD_DIR/nux" "$PREFIX/bin/nux"

# Ship the self-hosted stdlib.
if [ -d "$SRC_DIR/lib" ]; then
  cp -r "$SRC_DIR/lib"/. "$PREFIX/lib/nux/std/"
fi

# Register the toolchain so `nuxc` finds the stdlib.
if [ -w /etc ] || [ "$(id -u)" = "0" ]; then
  printf 'NUX_STD=%s/lib/nux/std\n' "$PREFIX" > /etc/nux.conf
else
  printf 'NUX_STD=%s/lib/nux/std\n' "$PREFIX" > "$HOME/.nux.conf"
fi

echo "installed:"
  "$PREFIX/bin/nuxc" --version || true
echo
echo "Add $PREFIX/bin to PATH if needed. Uninstall with: $0 --uninstall"
