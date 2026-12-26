#!/bin/sh
# install-macos.sh — Nux_Lang installer for macOS 13+ (x86_64 and arm64)
#
# Installs to /usr/local (Intel) or /opt/homebrew-oss/nux (Apple Silicon)
# unless --prefix overrides. Ships a Homebrew formula alongside for
# `brew install ./packaging/nux.rb`.
#
# Usage:
#   sudo ./install-macos.sh
#   sudo ./install-macos.sh --prefix /opt/nux
#   ./install-macos.sh --uninstall
set -eu

ARCH="$(uname -m)"
if [ "$ARCH" = "x86_64" ]; then
  DEFAULT_PREFIX="/usr/local"
else
  DEFAULT_PREFIX="/opt/nux"
fi
PREFIX="${NUX_PREFIX:-$DEFAULT_PREFIX}"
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

echo "== Nux_Lang macOS installer ($ARCH) =="

if [ ! -x "$BUILD_DIR/nuxc" ]; then
  echo "error: $BUILD_DIR/nuxc not found. Run ./build.sh first." >&2
  exit 1
fi

mkdir -p "$PREFIX/bin" "$PREFIX/lib/nux/std" "$PREFIX/share/nux"
install -m 0755 "$BUILD_DIR/nuxc" "$PREFIX/bin/nuxc"
[ -x "$BUILD_DIR/nux" ] && install -m 0755 "$BUILD_DIR/nux" "$PREFIX/bin/nux"

if [ -d "$SRC_DIR/lib" ]; then
  cp -R "$SRC_DIR/lib"/. "$PREFIX/lib/nux/std/"
fi

printf 'NUX_STD=%s/lib/nux/std\n' "$PREFIX" > "$HOME/.nux.conf"

echo "installed:"
"$PREFIX/bin/nuxc" --version || true
echo
echo "Optional Homebrew install:"
echo "  brew install $SRC_DIR/packaging/nux.rb"
echo "Uninstall with: $0 --uninstall"
