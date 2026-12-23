#!/bin/sh
# installers/lib.sh — shared functions for the package builders
#
# POSIX shell only, and deliberately plain: an installer that needs bash, coreutils and a particular tar is an installer
# that fails on the one machine somebody actually has. Everything here is checked against what POSIX sh provides and
# what the five target systems ship by default.
#
# The one thing every function has in common: it fails loudly. A packaging script that half-succeeds produces a package
# that installs and does not work, which is worse than a build that stops.

set -eu

# ─── Paths ─────────────────────────────────────────────────────────────────

# The repository root, derived from this file's location so the scripts work from any directory.
installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root_dir=$(CDPATH= cd -- "$installers_dir/.." && pwd)

dist_dir="$root_dir/dist"
stage_root="$dist_dir/stage"

# ─── Output ────────────────────────────────────────────────────────────────

say() {
    printf '%s\n' "$*"
}

warn() {
    printf 'warning: %s\n' "$*" >&2
}

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

# ─── Versioning ────────────────────────────────────────────────────────────

# The version comes from the git tag when there is one, and from the caller otherwise. A package whose version does not
# match its contents is a support problem nobody can resolve.
detect_version() {
    if [ -n "${NUX_VERSION:-}" ]; then
        printf '%s\n' "$NUX_VERSION"
        return
    fi

    if tag=$(git -C "$root_dir" describe --tags --abbrev=0 2>/dev/null); then
        printf '%s\n' "${tag#v}"
        return
    fi

    printf '0.5.0-dev\n'
}

# ─── Payload ───────────────────────────────────────────────────────────────

# Copy the parts of the tree that a user needs, and nothing else.
#
# What goes in: the standard library, the compiler sources (so the toolchain can be rebuilt from itself), the docs, the
# examples, the targets, the boards, the frameworks and the licence. What stays out: the test fixtures, the CI
# configuration and the vendored Rust tree — a user installing a language does not need the compiler's own tests.
stage_payload() {
    stage="$1"

    mkdir -p "$stage/bin" "$stage/lib" "$stage/share/nux"

    # The compiler binary, if one was built. Without it the package still installs the sources, which is what a
    # bootstrap needs — and the installer says so rather than pretending a binary is there.
    if [ -f "$root_dir/bootstrap/stage0/nuxc" ]; then
        cp "$root_dir/bootstrap/stage0/nuxc" "$stage/bin/nux"
        chmod 755 "$stage/bin/nux"
    elif [ -f "$root_dir/dist/bin/nux" ]; then
        cp "$root_dir/dist/bin/nux" "$stage/bin/nux"
        chmod 755 "$stage/bin/nux"
    else
        warn "no compiler binary found; the package will install sources only"
    fi

    # The standard library, which is the part that is pure Nux and therefore portable.
    if [ -d "$root_dir/lib/nuxstd" ]; then
        mkdir -p "$stage/lib/nuxstd"
        cp -R "$root_dir/lib/nuxstd/." "$stage/lib/nuxstd/"
    fi

    # The compiler's own sources: a language that ships without them cannot be bootstrapped, which is the whole point.
    if [ -d "$root_dir/nux/compiler" ]; then
        mkdir -p "$stage/lib/nux/compiler"
        cp -R "$root_dir/nux/compiler/." "$stage/lib/nux/compiler/"
    fi

    for dir in docs examples nux/targets boards frameworks; do
        if [ -d "$root_dir/$dir" ]; then
            mkdir -p "$stage/share/nux/$(dirname "$dir")"
            cp -R "$root_dir/$dir" "$stage/share/nux/$dir"
        fi
    done

    if [ -f "$root_dir/LICENSE" ]; then
        cp "$root_dir/LICENSE" "$stage/LICENSE"
    fi
    if [ -f "$root_dir/README.md" ]; then
        cp "$root_dir/README.md" "$stage/README.md"
    fi

    # The installer and its inverse travel with the package, so a user who downloads one file has everything needed to
    # install and to remove it.
    cp "$installers_dir/install.sh" "$stage/install.sh"
    cp "$installers_dir/uninstall.sh" "$stage/uninstall.sh"
    chmod 755 "$stage/install.sh" "$stage/uninstall.sh"
}

# A version file, so an installed tree can say what it is without consulting git.
write_version_file() {
    stage="$1"
    version="$2"

    {
        printf 'version = %s\n' "$version"
        printf 'built = %s\n' "$(date -u '+%Y-%m-%dT%H:%M:%SZ')"
        printf 'commit = %s\n' "$(git -C "$root_dir" rev-parse --short HEAD 2>/dev/null || printf 'unknown')"
        printf 'platform = %s\n' "$3"
    } > "$stage/VERSION"
}

# ─── Archives ──────────────────────────────────────────────────────────────

# A tar.gz that extracts into a single directory. The `-C dir .` form with an explicit name keeps the archive from
# carrying the absolute path of the build machine, which is a leak and a portability bug at once.
make_tarball() {
    stage="$1"
    name="$2"
    output="$dist_dir/$name.tar.gz"

    # BSD tar and GNU tar disagree about flags; --format is the one both accept for a portable archive.
    ( cd "$stage" && tar --format ustar -czf "$output" . ) 2>/dev/null \
        || ( cd "$stage" && tar -czf "$output" . )

    say "  $output"
}

make_zip() {
    stage="$1"
    name="$2"
    output="$dist_dir/$name.zip"

    if command -v zip >/dev/null 2>&1; then
        ( cd "$stage" && zip -qr "$output" . )
        say "  $output"
        return
    fi

    # No zip on the build machine. A tar.gz is not a substitute for a Windows user, so the build says what is missing
    # rather than producing a package with the wrong extension.
    warn "zip is not installed; cannot build $name.zip"
}

# ─── Checksums ─────────────────────────────────────────────────────────────

# One file with every package's hash, in the format `sha256sum -c` reads. A download page without checksums is a download
# page that asks for trust it has not earned.
write_checksums() {
    output="$dist_dir/SHA256SUMS"
    : > "$output"

    for file in "$dist_dir"/*.tar.gz "$dist_dir"/*.zip; do
        [ -f "$file" ] || continue

        base=$(basename "$file")
        if command -v sha256sum >/dev/null 2>&1; then
            sum=$(sha256sum "$file" | cut -d' ' -f1)
        else
            sum=$(shasum -a 256 "$file" | cut -d' ' -f1)
        fi

        printf '%s  %s\n' "$sum" "$base" >> "$output"
    done

    say "  $output"
}
