# Testing Nux

Install the offline x64 SDK on Intel/AMD Windows 10 or newer.
Open Nux Terminal from Start. Setup leaves global PATH unchanged.
Uninstall through Installed Apps. Setup is unsigned. Compare its
SHA-256 hash with a trusted copy before running it.

```
nux version
nux doctor
nux check native\weekday.nux
nux run native\weekday.nux
nux verify-frontend
```

Expect Tuesday and two identical frontend rebuilds. Run nux test
inside a Bonfort project.

## Experimental legacy console targets

```
nux build native\weekday.nux day.exe --target windows-x86
nux build native\weekday.nux day.elf --target linux-i386
nux build native\weekday.nux day.macho --target macos-x64
```

Copy only the output file. These targets use the tiny profile without
heap operations or GUI. Missing runtime helpers such as 64-bit division
on some 32-bit targets cause link errors.

* Windows x86 uses PE32 subsystem 5.01. Run day.exe in a command prompt.
  Legacy Test Setup installs just the demo and its uninstaller in
  %LOCALAPPDATA%\NuxLegacyTest.
* Linux uses a static executable and the i386 int 0x80 ABI. Run
  `chmod +x day.elf && ./day.elf`. Requires 32-bit kernel support.
* Intel OS X uses Mach-O x86-64 with deployment target 10.9 and libSystem.
  Run `chmod +x day.macho && ./day.macho`. No signing or notarization.

PE32 was tested on modern Windows, Linux in CPU emulation with simulated
system calls, and Mach-O by inspecting the binary. Vintage hardware is
unverified. Classic Mac OS, 68k, PowerPC and other Unix ABIs are unsupported.
The SDK itself still requires a modern Windows x64 host.
