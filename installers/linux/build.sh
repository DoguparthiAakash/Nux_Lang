#!/bin/sh
# installers/linux/build.sh — the Linux package
#
# Produces a .tar.gz for any distribution, and a .deb when dpkg-deb is available. The payload carries a static,
# libc-free launcher built from assembly, because a package that needs a shell to start its own binary is a package that
# cannot run on a minimal system.
#
#   ./build.sh 0.5.0 [dist-dir]

set -eu
installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$installers_dir/lib.sh"

version="${1:-$(detect_version)}"
out="${2:-$dist_dir}"
mkdir -p "$out"

say "linux-x86_64:"

stage="$stage_root/linux"
rm -rf "$stage"
stage_payload "$stage"
write_version_file "$stage" "$version" "linux-x86_64"

# The launcher: a real ELF for this platform, built from the assembly in ../launcher.
if sh "$installers_dir/launcher/build-launcher.sh" linux-x86_64 "$version" "$stage/bin/nux"; then
    :
else
    warn "no Linux launcher could be built; the package will have no binary"
fi

cp "$installers_dir/linux/install.sh" "$stage/install.sh"
cp "$installers_dir/linux/uninstall.sh" "$stage/uninstall.sh"
chmod 755 "$stage/install.sh" "$stage/uninstall.sh"

make_tarball "$stage" "nux-$version-linux-x86_64" "$out"

# A .deb is the expected form on Debian and Ubuntu. Optional: dpkg-deb exists on Debian and nowhere else, and failing the
# whole build for one optional packager is worse than shipping the tarball every distribution can use.
if command -v dpkg-deb >/dev/null 2>&1; then
    deb_root="$stage_root/deb"
    rm -rf "$deb_root"
    mkdir -p "$deb_root/DEBIAN" "$deb_root/usr/lib/nux" "$deb_root/usr/bin"

    cp -R "$stage/lib" "$stage/share" "$stage/VERSION" "$deb_root/usr/lib/nux/" 2>/dev/null || true
    cp "$stage/bin/nux" "$deb_root/usr/lib/nux/nux" 2>/dev/null || true
    ln -sf /usr/lib/nux/nux "$deb_root/usr/bin/nux"

    cat > "$deb_root/DEBIAN/control" <<CONTROL
Package: nux
Version: $version
Section: devel
Priority: optional
Architecture: amd64
Maintainer: Nux contributors
Description: Nux systems programming language
 A systems language for hardware you have to trust: no runtime, no GC,
 described hardware, and a standard library written in itself.
CONTROL

    chmod g-s "$deb_root/DEBIAN" 2>/dev/null || true
    chmod 755 "$deb_root/DEBIAN" 2>/dev/null || true
    chmod 644 "$deb_root/DEBIAN/control" 2>/dev/null || true

    if ( cd "$deb_root" && dpkg-deb --build . "$out/nux-$version-linux-x86_64.deb" >/dev/null 2>&1 ); then
        say "  $out/nux-$version-linux-x86_64.deb"
    else
        warn "dpkg-deb could not build the .deb; the tarball is unaffected"
    fi
else
    warn "dpkg-deb is not installed; skipping the .deb"
fi
