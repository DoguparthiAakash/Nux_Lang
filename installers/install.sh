#!/bin/sh
# installers/install.sh — install Nux from an unpacked package
#
#   ./install.sh                      # into ~/.nux, the default
#   ./install.sh --prefix /usr/local  # system-wide
#   ./install.sh --no-path            # copy files, do not touch any profile
#   ./install.sh --uninstall          # remove an installation
#
# The rules this script follows, and each one is a decision:
#
#   * **No sudo.** A toolchain that requires root to install is a toolchain that cannot be installed on a shared machine.
#     The default prefix is in the user's home; a system prefix is opt-in.
#   * **No silent edits to a shell profile.** The PATH line is added once, marked with a comment, and can be skipped
#     entirely. An installer that appends to a profile on every run leaves a file nobody can read after five upgrades.
#   * **Idempotent.** Running it twice produces one installation, not two.
#   * **Reversible.** Everything it creates is under the prefix and listed in a manifest, so uninstalling removes exactly
#     what was installed and nothing else.

set -eu

package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

prefix="${NUX_PREFIX:-$HOME/.nux}"
add_to_path=1
uninstall=0

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix)
            shift
            [ $# -gt 0 ] || { printf 'error: --prefix needs a value\n' >&2; exit 1; }
            prefix="$1"
            ;;
        --no-path) add_to_path=0 ;;
        --uninstall) uninstall=1 ;;
        -h|--help)
            sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            printf 'error: unknown option: %s\n' "$1" >&2
            exit 1
            ;;
    esac
    shift
done

say() { printf '%s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

manifest="$prefix/MANIFEST"

# ─── PATH ──────────────────────────────────────────────────────────────────

path_marker="# added by the nux installer"

detect_profile() {
    # The profile for the shell the user is actually in, falling back to the POSIX one. Writing to .bashrc for somebody
    # running zsh is an installer that does nothing and says it worked.
    case "${SHELL:-}" in
        */zsh)  printf '%s\n' "${ZDOTDIR:-$HOME}/.zshrc" ;;
        */bash) printf '%s\n' "$HOME/.bashrc" ;;
        */fish) printf '%s\n' "$HOME/.config/fish/config.fish" ;;
        *)      printf '%s\n' "$HOME/.profile" ;;
    esac
}

profile=$(detect_profile)

add_path_line() {
    [ -f "$profile" ] || touch "$profile"

    if grep -F "$path_marker" "$profile" >/dev/null 2>&1; then
        say "  PATH already configured in $profile"
        return
    fi

    {
        printf '\n%s\n' "$path_marker"
        printf 'export PATH="%s/bin:$PATH"\n' "$prefix"
    } >> "$profile"

    say "  added $prefix/bin to PATH in $profile"
    say "  run: . $profile   (or open a new shell)"
}

remove_path_line() {
    for candidate in "$HOME/.profile" "$HOME/.bashrc" "$HOME/.zshrc" "${ZDOTDIR:-$HOME}/.zshrc" "$HOME/.config/fish/config.fish"; do
        [ -f "$candidate" ] || continue
        grep -F "$path_marker" "$candidate" >/dev/null 2>&1 || continue

        # Remove the marker line and the export that follows it, and nothing else. A sed that rewrote the whole file
        # would be an installer editing somebody's shell configuration, which is not its business.
        sed -e "/$path_marker/,+1d" "$candidate" > "$candidate.nux-tmp"
        mv "$candidate.nux-tmp" "$candidate"
        say "  removed the PATH line from $candidate"
    done
}

# ─── Uninstall ─────────────────────────────────────────────────────────────

if [ "$uninstall" -eq 1 ]; then
    if [ ! -f "$manifest" ]; then
        die "nothing installed at $prefix (no MANIFEST)"
    fi

    say "removing $prefix"

    # Sort into a file first, then read it: `while ... done < file | sort` sorts the loop's *output*, not its input, and
    # the result is directories visited before the files inside them.
    sort -r "$manifest" > "$manifest.removal"

    while IFS= read -r entry; do
        [ -e "$entry" ] || continue
        if [ -d "$entry" ]; then
            # rmdir, not rm -rf: it removes an empty directory and refuses a non-empty one, so a manifest that is wrong
            # cannot delete something that was not installed.
            rmdir "$entry" 2>/dev/null || true
        else
            rm -f "$entry"
        fi
    done < "$manifest.removal"

    rm -f "$manifest.removal"

    rm -f "$manifest"

    # The prefix itself, if nothing else lives there. rmdir refuses a non-empty directory, which is what keeps this from
    # removing somebody's home directory when they installed into it by mistake.
    rmdir "$prefix" 2>/dev/null || true

    remove_path_line

    say "removed. The shell profile was left with its marker comment removed and nothing else changed."
    exit 0
fi

# ─── Install ───────────────────────────────────────────────────────────────

[ -f "$package_dir/VERSION" ] || die "this does not look like a Nux package (no VERSION file)"

version=$(sed -n 's/^version = //p' "$package_dir/VERSION")
say "installing nux $version into $prefix"

mkdir -p "$prefix"

# Record every path created, so uninstall is exact rather than "delete the prefix and hope".
: > "$manifest"

copy_tree() {
    source_dir="$1"
    target_dir="$2"

    [ -d "$source_dir" ] || return 0
    mkdir -p "$target_dir"
    printf '%s\n' "$target_dir" >> "$manifest"

    # A plain copy loop rather than `cp -R`: it lets each file be recorded, and it works the same on BSD and GNU.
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

# The binary, if the package has one. A source-only package is a normal outcome, not an error: the bootstrap produces the
# compiler, and a user who downloaded the sources knows that.
if [ -d "$package_dir/bin" ] && [ -n "$(ls -A "$package_dir/bin" 2>/dev/null || true)" ]; then
    copy_tree "$package_dir/bin" "$prefix/bin"
    chmod 755 "$prefix/bin"/* 2>/dev/null || true
    say "  installed the compiler to $prefix/bin"
else
    say "  this package has no compiler binary; sources only"
    say "  build it with: nux self build   (see bootstrap/README.md)"
fi

for dir in lib share; do
    if [ -d "$package_dir/$dir" ]; then
        copy_tree "$package_dir/$dir" "$prefix/$dir"
        say "  installed $dir/"
    fi
done

for file in VERSION LICENSE README.md; do
    if [ -f "$package_dir/$file" ]; then
        cp "$package_dir/$file" "$prefix/$file"
        printf '%s\n' "$prefix/$file" >> "$manifest"
    fi
done

if [ "$add_to_path" -eq 1 ]; then
    add_path_line
fi

say ""
say "installed. Next:"
say "  nux --help"
say "  nux run examples/hello.nux"
say ""
say "the standard library is at $prefix/lib/nuxstd, the compiler sources at $prefix/lib/nux/compiler"
