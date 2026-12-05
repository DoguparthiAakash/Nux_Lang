// Reset into Nux directly. These profiles start from internal flash, with
// no initialized globals, heap, C startup objects or platform libraries.
struct Board {
  const char *name, *target;
  unsigned flash, ram, vectors;
};
inline const Board boards[] = {
    {"stm32f407vg", "cortex-m4", 1024 * 1024, 128 * 1024, 98},
    {"stm32f401re", "cortex-m4", 512 * 1024, 96 * 1024, 101},
    {"stm32f103c8", "cortex-m3", 64 * 1024, 20 * 1024, 59}};

inline const char *bootIR = R"(
define void @nux_fault() noreturn nounwind {
 call void @nux_exit(i32 2)
 unreachable
}
define void @nux_exit(i32 %code) noreturn nounwind {
 store volatile i32 %code, ptr inttoptr(i32 536870912 to ptr), align 4
 br label %halt
halt:
 br label %halt
}
)";

// Compile the support routines with the same target ABI as the application.
void buildMemoryRuntime(LLVM &llvm, const Target &target, fs::path dir) {
  wchar_t module[32768];
  auto len = GetModuleFileNameW(nullptr, module, 32768);
  if (!len || len == 32768)
    throw std::runtime_error("cannot locate cortex runtime");
  auto path =
      fs::path(module).parent_path().parent_path() / "cortex_runtime.nux";
  std::ifstream file(path, std::ios::binary);
  if (!file)
    throw std::runtime_error("missing cortex_runtime.nux");
  direct::Lower runtime;
  runtime.library = runtime.tiny = true;
  auto ir = runtime.compile(
      std::string(std::istreambuf_iterator<char>(file), {}), false, true);
  // Only this private module uses unprefixed compiler support symbols.
  for (auto name : {"memcpy", "memset", "memmove"}) {
    std::string key = std::string("@nx_") + name + "(";
    auto pos = ir.find(key);
    if (pos == std::string::npos)
      throw std::runtime_error("incomplete cortex runtime");
    ir.erase(pos + 1, 3);
  }
  llvm.object(target, ir, dir / "runtime.obj", true);
}

void linkFirmware(const Board &b, fs::path bin, fs::path dir, fs::path output) {
  bool raw = output.extension() == ".bin";
  if (!raw && output.extension() != ".elf")
    throw std::runtime_error("expected .bin or .elf output");
  auto script = dir / "board.ld";
  std::ofstream f(script);
  f.exceptions(std::ios::badbit | std::ios::failbit);
  f << "ENTRY(nux_start)\nMEMORY { FLASH(rx) : ORIGIN = 0x08000000, LENGTH = "
    << b.flash
    << " }\n"
       "SECTIONS {\n .vectors : { LONG("
    << (0x20000000u + b.ram) << ") LONG(nux_start | 1)\n";
  // Reserve all implemented slots; unhandled exceptions stop with
  // status 2.
  for (int i = 2; i < b.vectors; ++i)
    f << (i == 7 || i == 8 || i == 9 || i == 10 || i == 13
              ? "LONG(0)\n"
              : "LONG(nux_fault | 1)\n");
  f << "} > FLASH\n .text : { *(.text*) *(.rodata*) } > FLASH\n"
       " .mutable : { *(.data*) *(.bss*) *(COMMON) } > FLASH\n"
       " ASSERT(SIZEOF(.mutable) == 0, \"mutable globals need startup "
       "initialization\")\n"
       " /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) } }\n";
  f.close();
  auto ld = bin / "lld.exe", result = dir / "image";
  if (_wspawnl(_P_WAIT, ld.c_str(), quoted(ld).c_str(), L"-flavor", L"gnu", L"--no-undefined",
               L"--gc-sections", L"-u", L"nux_fault",
               quoted(dir / "runtime.obj").c_str(), L"--fatal-warnings", L"-T",
               quoted(script).c_str(), quoted(dir / "app.obj").c_str(), L"-o",
               quoted(result).c_str(),
               raw ? L"--oformat=binary" : L"--build-id=none", nullptr))
    throw std::runtime_error(
        "firmware link failed; unsupported runtime helpers or missing ld.lld");
  fs::copy_file(result, output, fs::copy_options::overwrite_existing);
}
