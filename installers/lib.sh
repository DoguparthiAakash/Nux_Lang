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

# The repository root. A platform builder sets `installers_dir` before sourcing this file, because when lib.sh is sourced from
# `installers/linux/build.sh` its own `$0` is the builder rather than the library — and a path computed from the wrong file is
# a package built from the wrong tree.
if [ -z "${installers_dir:-}" ]; then
    installers_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
fi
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
    # The shared install machinery travels with the package: a platform installer that sourced something outside the
    # download would be a package that only works in a checkout.
    cp "$installers_dir/lib.sh" "$stage/install-lib.sh"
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
    out_dir="${3:-$dist_dir}"
    output="$out_dir/$name.tar.gz"

    # BSD tar and GNU tar disagree about flags; --format is the one both accept for a portable archive.
    ( cd "$stage" && tar --format ustar -czf "$output" . ) 2>/dev/null \
        || ( cd "$stage" && tar -czf "$output" . )

    say "  $output"
}

make_zip() {
    stage="$1"
    name="$2"
    out_dir="${3:-$dist_dir}"
    output="$out_dir/$name.zip"

    if command -v zip >/dev/null 2>&1; then
        ( cd "$stage" && zip -qr "$output" . )
        say "  $output"
        return
    fi

    # A Windows runner has no `zip`, and a package that cannot be built on the platform it is for is the one case that must
    # not be a warning. Compress-Archive is PowerShell's own zip and is always present on Windows.
    if command -v powershell >/dev/null 2>&1; then
        # Under Git Bash `pwd` gives /d/a/..., which PowerShell cannot resolve; cygpath is what converts it. Without the
        # conversion Compress-Archive fails with "not a valid file system path" and the package silently does not exist.
        win_stage=$(cygpath -w "$(cd "$stage" && pwd)" 2>/dev/null || (cd "$stage" && pwd))
        win_out=$(cygpath -w "$(cd "$out_dir" && pwd)" 2>/dev/null || (cd "$out_dir" && pwd))

        if powershell -NoProfile -Command \
            "Compress-Archive -Path '$win_stage\\*' -DestinationPath '$win_out\\$name.zip' -Force" >/dev/null 2>&1; then
            say "  $output"
            return
        fi

        warn "Compress-Archive failed for $name.zip"
    fi

    if command -v python3 >/dev/null 2>&1; then
        ( cd "$stage" && python3 -m zipfile -c "$output" . )
        say "  $output"
        return
    fi

    # No zip on the build machine at all. A tar.gz is not a substitute for a Windows user, so the build fails rather than
    # producing a package with the wrong extension — and an empty artifact that looks like a success.
    die "no way to build $name.zip on this machine (need zip, powershell or python3)"
}

# ─── Checksums ─────────────────────────────────────────────────────────────

# One file with every package's hash, in the format `sha256sum -c` reads. A download page without checksums is a download
# page that asks for trust it has not earned.
write_checksums() {
    out_dir="${1:-$dist_dir}"
    output="$out_dir/SHA256SUMS"
    : > "$output"

    for file in "$out_dir"/*.tar.gz "$out_dir"/*.zip "$out_dir"/*.deb; do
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

# ─── Installing (shared by every platform's install.sh) ────────────────────

# Copy the payload into the prefix, recording every path created.
#
# The manifest is the whole reason uninstall is exact rather than "delete the prefix and hope": every file and directory
# this creates is written down, and removal walks that list backwards.
install_payload() {
    package_dir="$1"
    prefix="$2"
    manifest="$prefix/MANIFEST"

    mkdir -p "$prefix"
    : > "$manifest"

    install_tree() {
        source_dir="$1"
        target_dir="$2"

        [ -d "$source_dir" ] || return 0
        mkdir -p "$target_dir"
        printf '%s\n' "$target_dir" >> "$manifest"

        find "$source_dir" -type d | while IFS= read -r dir; do
            relative=${dir#"$source_dir"}
            mkdir -p "$target_dir$relative"
            printf '%s\n' "$target_dir$relative" >> "$manifest"
        done

        find "$source_dir" -type f | while IFS= read -r file; do
            relative=${file#"$source_dir"}
            cp "$file" "$target_dir$relative"
            printf '%s\n' "$target_dir$relative" >> "$manifest"
        done
    }

    for dir in bin lib share; do
        if [ -d "$package_dir/$dir" ]; then
            install_tree "$package_dir/$dir" "$prefix/$dir"
        fi
    done

    for file in VERSION LICENSE README.md; do
        if [ -f "$package_dir/$file" ]; then
            cp "$package_dir/$file" "$prefix/$file"
            printf '%s\n' "$prefix/$file" >> "$manifest"
        fi
    done

    if [ -d "$package_dir/bin" ]; then
        chmod 755 "$prefix"/bin/* 2>/dev/null || true
    fi
}

# Remove an installation using its manifest.
#
# `rmdir` rather than `rm -rf`: it removes an empty directory and refuses a non-empty one, so a wrong manifest cannot delete
# something that was not installed.
remove_payload() {
    prefix="$1"
    manifest="$prefix/MANIFEST"

    [ -f "$manifest" ] || die "nothing installed at $prefix (no MANIFEST)"

    sort -r "$manifest" > "$manifest.removal"

    while IFS= read -r entry; do
        [ -e "$entry" ] || continue
        if [ -d "$entry" ]; then
            rmdir "$entry" 2>/dev/null || true
        else
            rm -f "$entry"
        fi
    done < "$manifest.removal"

    rm -f "$manifest.removal" "$manifest"
    rmdir "$prefix" 2>/dev/null || true
}

# The profile for the shell the user is actually in. Writing to .bashrc for somebody running zsh is an installer that does
# nothing and says it worked.
profile_for_shell() {
    case "${SHELL:-}" in
        */zsh)  printf '%s\n' "${ZDOTDIR:-$HOME}/.zshrc" ;;
        */bash) printf '%s\n' "$HOME/.bashrc" ;;
        */ksh)  printf '%s\n' "$HOME/.kshrc" ;;
        */fish) printf '%s\n' "$HOME/.config/fish/config.fish" ;;
        *)      printf '%s\n' "$HOME/.profile" ;;
    esac
}

path_marker() {
    printf '%s\n' "# added by the nux installer"
}

add_path_line() {
    prefix="$1"
    profile=$(profile_for_shell)

    [ -f "$profile" ] || touch "$profile"

    if grep -F "$(path_marker)" "$profile" >/dev/null 2>&1; then
        say "  PATH already configured in $profile"
        return
    fi

    {
        printf '\n'
        path_marker
        printf 'export PATH="%s/bin:$PATH"\n' "$prefix"
    } >> "$profile"

    say "  added $prefix/bin to PATH in $profile"
    say "  run: . $profile   (or open a new shell)"
}

remove_path_line() {
    for candidate in "$HOME/.profile" "$HOME/.bashrc" "$HOME/.zshrc" "${ZDOTDIR:-$HOME}/.zshrc" "$HOME/.kshrc" "$HOME/.config/fish/config.fish"; do
        [ -f "$candidate" ] || continue
        grep -F "$(path_marker)" "$candidate" >/dev/null 2>&1 || continue

        sed -e "/$(path_marker)/,+1d" "$candidate" > "$candidate.nux-tmp"
        mv "$candidate.nux-tmp" "$candidate"
        say "  removed the PATH line from $candidate"
    done
}
