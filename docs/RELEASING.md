# Releasing

## What a release contains

Six files, one payload:

| File | Platform |
|---|---|
| `nux-<v>-linux-x86_64.tar.gz` | Linux, any distribution |
| `nux-<v>-linux-x86_64.deb` | Debian and Ubuntu |
| `nux-<v>-macos.tar.gz` | macOS, either architecture |
| `nux-<v>-bsd-x86_64.tar.gz` | FreeBSD, OpenBSD, NetBSD |
| `nux-<v>-unix.tar.gz` | anything else with a POSIX shell |
| `nux-<v>-windows-x86_64.zip` | Windows |

Plus `SHA256SUMS`. A download page without checksums asks for trust it has not earned.

## The procedure

```sh
# 1. build every package
installers/build.sh all --version 0.5.0

# 2. verify what you are about to publish
cd dist && sha256sum -c SHA256SUMS && cd ..

# 3. install one of them, on a machine that is not the build machine
tar xzf dist/nux-0.5.0-linux-x86_64.tar.gz -C /tmp/nuxtest
/tmp/nuxtest/install.sh --prefix /tmp/nuxtest/prefix
/tmp/nuxtest/install.sh --prefix /tmp/nuxtest/prefix --uninstall

# 4. tag and publish
git tag -a v0.5.0 -m "Nux 0.5.0"
git push origin v0.5.0
gh release create v0.5.0 dist/*.tar.gz dist/*.zip dist/*.deb dist/SHA256SUMS \
    --title "Nux 0.5.0" --notes-file CHANGELOG.md
```

## Rules

1. **The version in the tag, the package name and `VERSION` inside the package must agree.** A package whose version does not
   match its contents is a support problem nobody can resolve.
2. **Test the installer, not the package.** Untarring successfully proves the archive is valid; installing and uninstalling
   proves the installer is.
3. **A source-only package is a legitimate release** while the seed is unpinned. The installer says so and tells the user
   what to run next. A package that claimed to contain a compiler it did not have would be worse.
4. **Test the installer the way a user runs it.** On Windows that means double-clicking the file a download page links to,
   not running PowerShell with a flag that the user will not know about. An installer that needs a policy change to start is
   an installer that does not start.
5. **Never re-upload an asset with the same name.** The checksums in the release notes would be wrong for everyone who
   downloaded the first one.

## What is not automated yet

`.github/workflows/release.yml` builds the Rust-based packages; `.github/workflows/ci.yml` builds and verifies these five and
uploads them as workflow artifacts. Wiring the two together — so a tag publishes them without a local build — needs the seed
pinned first, because a release that cannot be reproduced is a release that cannot be trusted.
