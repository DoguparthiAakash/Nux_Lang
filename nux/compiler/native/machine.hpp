// LLVM C ABI loaded only for application compilation. No compiler subprocess.
struct Target {
  const char *name, *arch, *triple, *cpu, *features;
  const wchar_t *machine;
  bool narrow = false;
};
inline const Target targets[] = {
    {"windows-x64", "X86", "x86_64-pc-windows-msvc", "x86-64", "",
     L"/machine:x64"},
    {"windows-arm64", "AArch64", "aarch64-pc-windows-msvc", "generic", "",
     L"/machine:arm64"},
    {"macos-x64", "X86", "x86_64-apple-macosx10.9", "x86-64", "", nullptr},
    {"linux-i386", "X86", "i386-unknown-linux-gnu", "i386", "-sse,-sse2,-mmx",
     nullptr},
    {"windows-x86", "X86", "i386-pc-windows-msvc", "i386", "-sse,-sse2,-mmx",
     L"/machine:x86"},
    {"wasm32-nuxe", "WebAssembly", "wasm32-unknown-unknown", "generic",
     "+bulk-memory", nullptr},
    {"cortex-m0", "ARM", "thumbv6m-none-eabi", "cortex-m0", "", nullptr, true},
    {"cortex-m7", "ARM", "thumbv7em-none-eabi", "cortex-m7", "", nullptr, true},
    {"cortex-m33", "ARM", "thumbv8m.main-none-eabi", "cortex-m33", "", nullptr,
     true},
    {"armv7a-none", "ARM", "armv7a-none-eabi", "cortex-a9", "", nullptr, true},
    {"riscv32-none", "RISCV", "riscv32-unknown-elf", "generic-rv32", "+m,+a,+c",
     nullptr, true},
    {"esp32c3","RISCV","riscv32-unknown-elf","generic-rv32","+m,+c",nullptr,true},
    {"rv32i", "RISCV", "riscv32-unknown-elf", "generic-rv32", "", nullptr,
     true},
    {"rv64i", "RISCV", "riscv64-unknown-elf", "generic-rv64", "", nullptr,
     false},
    {"i386-none", "X86", "i386-unknown-none-elf", "i386", "", nullptr, true},
    {"ppc32-none", "PowerPC", "powerpc-unknown-none", "generic", "", nullptr,
     true},
    {"ppc64le-none", "PowerPC", "powerpc64le-unknown-none", "pwr8", "", nullptr,
     false},
    {"mipsel-none", "Mips", "mipsel-unknown-none", "mips32r2", "", nullptr,
     true},
    {"sparc-none", "Sparc", "sparc-unknown-none", "v8", "", nullptr, true},
    {"s390x-none", "SystemZ", "s390x-unknown-none", "z10", "", nullptr, false},
    {"loongarch64-none", "LoongArch", "loongarch64-unknown-none",
     "generic-la64", "+f,+d", nullptr, false},
    {"cortex-m3", "ARM", "thumbv7m-none-eabi", "cortex-m3", "", nullptr},
    {"cortex-m4", "ARM", "thumbv7em-none-eabi", "cortex-m4", "", nullptr},
    {"aarch64-none", "AArch64", "aarch64-none-elf", "generic", "", nullptr},
    {"riscv64-none", "RISCV", "riscv64-unknown-elf", "generic-rv64",
     "+m,+a,+f,+d", nullptr},
    {"x86_64-none", "X86", "x86_64-unknown-none-elf", "x86-64", "", nullptr}};

struct LLVM {
  using P = void *;
  using S = const char *;
  fs::path bin;
  HMODULE dll;
  LLVM() {
    auto overridePath = _wgetenv(L"NUX_LLVM_BIN");
    bin = overridePath ? fs::path(overridePath)
                       : fs::path(_wgetenv(L"ProgramFiles")) / "LLVM/bin";
    dll = LoadLibraryExW((bin / "LLVM-C.dll").c_str(), nullptr,
                         LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                             LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!dll)
      throw std::runtime_error(
          "LLVM-C.dll missing. Set NUX_LLVM_BIN to the LLVM bin directory.");
  }
  template <class F> F *api(std::string name) {
    auto p = GetProcAddress(dll, ("LLVM" + name).c_str());
    if (!p)
      throw std::runtime_error("LLVM library lacks " + name);
    return reinterpret_cast<F *>(p);
  }
  void object(const Target &t, const std::string &ir, fs::path path,
              bool tiny) {
    if (std::string(t.name) == "linux-i386")
      api<void()>("InitializeX86AsmParser")();
    for (auto part : {"TargetInfo", "Target", "TargetMC", "AsmPrinter"})
      api<void()>(std::string("Initialize") + t.arch + part)();
    P ctx = api<P()>("ContextCreate")(), mod = nullptr, target = nullptr,
      obj = nullptr;
    char *error = nullptr;
    auto check = [&](int failed) {
      if (failed)
        throw std::runtime_error(error ? error : "LLVM failure");
    };
    P buf = api<P(S, size_t, S)>("CreateMemoryBufferWithMemoryRangeCopy")(
        ir.data(), ir.size(), "nux");
    check(api<int(P, P, P *, char **)>("ParseIRInContext")(ctx, buf, &mod,
                                                           &error));
    check(api<int(P, int, char **)>("VerifyModule")(mod, 2, &error));
    check(api<int(S, P *, char **)>("GetTargetFromTriple")(t.triple, &target,
                                                           &error));
    P tm = api<P(P, S, S, S, int, int, int)>("CreateTargetMachine")(
        target, t.triple, t.cpu, t.features, 3, 0, 0);
    if (!tm)
      throw std::runtime_error("cannot create target machine");
    api<void(P, S)>("SetTarget")(mod, t.triple);
    P layout = api<P(P)>("CreateTargetDataLayout")(tm);
    api<void(P, P)>("SetModuleDataLayout")(mod, layout);
    P options = api<P()>("CreatePassBuilderOptions")();
    if (auto e = api<P(P, S, P, P)>("RunPasses")(
            mod, tiny ? "default<Oz>" : "default<O2>", tm, options))
      throw std::runtime_error(api<char *(P)>("GetErrorMessage")(e));
    check(api<int(P, P, int, char **, P *)>("TargetMachineEmitToMemoryBuffer")(
        tm, mod, 1, &error, &obj));
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.write(api<S(P)>("GetBufferStart")(obj),
              api<size_t(P)>("GetBufferSize")(obj));
    out.close();
    api<void(P)>("DisposeMemoryBuffer")(obj);
    api<void(P)>("DisposePassBuilderOptions")(options);
    api<void(P)>("DisposeTargetData")(layout);
    api<void(P)>("DisposeTargetMachine")(tm);
    api<void(P)>("DisposeModule")(mod);
    api<void(P)>("ContextDispose")(ctx);
  }
  void link(const Target &t, fs::path dir, bool library) {
    auto linker = bin / "lld.exe";
    auto def = dir / "kernel.def", lib = dir / "kernel.lib";
    // Large stack frames and aggregate copies can introduce these libcalls.
    // Import only referenced symbols, without a C runtime or SDK libraries.
    auto ntdef = dir / "nt.def", ntlib = dir / "nt.lib";
    auto imports = bin / (std::wstring(t.machine) == L"/machine:x64" ? "nux-x64"
                          : std::string(t.name) == "windows-x86"     ? "nux-x86"
                                                                 : "nux-arm64");
    if (fs::is_regular_file(imports / "kernel.lib") &&
        fs::is_regular_file(imports / "nt.lib")) {
      lib = imports / "kernel.lib";
      ntlib = imports / "nt.lib";
    } else {
      std::ofstream(ntdef)
          << "LIBRARY ntdll.dll\nEXPORTS\n__chkstk\nmemcpy\nmemmove\nmemset\n";
      if (_wspawnl(_P_WAIT, linker.c_str(), quoted(linker).c_str(), L"-flavor",
                   L"link", L"/lib", t.machine,
                   (L"/def:" + quoted(ntdef)).c_str(),
                   (L"/out:" + quoted(ntlib)).c_str(), nullptr))
        throw std::runtime_error("cannot create Windows support imports");
      std::ofstream(def)
          << "LIBRARY "
             "KERNEL32."
             "dll\nEXPORTS\nGetStdHandle\nWriteFile\nExitProcess\n"
             "GetProcessHeap\nHeapAlloc\nHeapFree\nLoadLibraryExW\nGetProcAddress\nFreeLibrary\n";
      if (_wspawnl(_P_WAIT, linker.c_str(), quoted(linker).c_str(), L"-flavor",
                   L"link", L"/lib", t.machine,
                   (L"/def:" + quoted(def)).c_str(),
                   (L"/out:" + quoted(lib)).c_str(), nullptr))
        throw std::runtime_error("cannot create kernel imports");
    }
    if (_wspawnl(_P_WAIT, linker.c_str(), quoted(linker).c_str(), L"-flavor",
                 L"link", t.machine, L"/nodefaultlib", L"/timestamp:0",
                 library ? L"/dll"
                 : std::string(t.name) == "windows-x86"
                     ? L"/subsystem:console,5.01"
                     : L"/subsystem:console",
                 library ? L"/noentry" : L"/entry:nux_start",
                 quoted(dir / "app.obj").c_str(), quoted(lib).c_str(),
                 quoted(ntlib).c_str(),
                 (L"/out:" + quoted(dir / "app.exe")).c_str(), nullptr))
      throw std::runtime_error("lld-link failed");
  }
};
