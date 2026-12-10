#include "legacy_ir.hpp"
#include "lower.hpp"
#include "machine.hpp"
#include "source_diagnostic.hpp"
#include "multi_target.hpp"

#include "firmware.hpp"
#include "limits.hpp"

int nativeBuild(int argc, wchar_t **argv) {
  std::wstring cmd = argv[1];
  bool run = cmd == L"run", object = cmd == L"object";
  bool analyze = cmd == L"check" || cmd == L"inspect";
  RunLimits limits;
  limits.parse(argc, argv, run);
  bool tiny = false;
  for (int i = 3; i < argc; ++i) {
    if (std::wstring(argv[i]) != L"--tiny")
      continue;
    if (tiny)
      throw std::runtime_error("duplicate --tiny");
    tiny = true;
    for (int j = i; j < argc; ++j)
      argv[j] = argv[j + 1];
    --argc;
    --i;
  }
  const Target *t = &targets[0];
  const Board *board = nullptr;
  if (cmd == L"firmware") {
    if (argc != 6 || std::wstring(argv[4]) != L"--board")
      throw std::runtime_error(
          "firmware source.nux output.bin|output.elf --board NAME");
    for (auto &b : boards)
      if (fs::path(argv[5]).string() == b.name)
        board = &b;
    if (!board)
      throw std::runtime_error("unknown board; use nux boards");
    for (auto &candidate : targets)
      if (std::string(candidate.name) == board->target)
        t = &candidate;
    tiny = true;
    argc = 4;
  }
  if (argc >= 5 && std::wstring(argv[argc - 2]) == L"--target" &&
      std::wstring(argv[argc - 1]) == L"unknown") {
    if (!object)
      throw std::runtime_error(
          "use nux object file.nux --target unknown for all profiles");
    return allObjects(argc - 2, argv, tiny);
  }
  bool unknown = argc >= 7 && std::wstring(argv[argc - 4]) == L"--target" &&
                 std::wstring(argv[argc - 3]) == L"unknown" &&
                 std::wstring(argv[argc - 2]) == L"--isa";
  if (unknown) {
    if (!object && !analyze)
      throw std::runtime_error(
          "unknown board requires object, check or inspect");
    argv[argc - 3] = argv[argc - 1];
    argc -= 2;
    tiny = true;
  }
  if (argc >= 5 && std::wstring(argv[argc - 2]) == L"--target") {
    t = nullptr;
    for (auto &candidate : targets)
      if (fs::path(argv[argc - 1]).string() == candidate.name)
        t = &candidate;
    if (!t)
      throw std::runtime_error(
          "unknown target. Use --target unknown --isa PROFILE with a "
          "freestanding profile from nux targets.");
    argc -= 2;
  }
  bool linux32 = std::string(t->name) == "linux-i386";
  bool mac = std::string(t->name) == "macos-x64";
  bool legacy = linux32 || std::string(t->name) == "windows-x86";
  if (unknown &&
      (t->machine || mac || linux32 || std::string(t->arch) == "WebAssembly"))
    throw std::runtime_error(
        "unknown board requires a freestanding ISA profile");
  if (legacy || mac) {
    tiny = true;
    if (!analyze && !object && cmd != L"build" && cmd != L"build-native")
      throw std::runtime_error("use build for legacy console targets");
  }
  if (argc < 3 || argc > (run || analyze ? 3 : 4) ||
      (!board && !analyze && !object && !linux32 && !mac && !t->machine) ||
      (run && t != targets))
    throw std::runtime_error(
        "invalid arguments or target. Use object for freestanding targets and "
        "build for cross-compilation.");
  fs::path input = argv[2];
  if (input.extension() != ".nux")
    throw std::runtime_error("expected .nux source");
  std::ifstream file(input, std::ios::binary);
  if (!file)
    throw std::runtime_error("cannot open Nux input");
  std::string source((std::istreambuf_iterator<char>(file)), {});
  if (source.starts_with("\xef\xbb\xbf"))
    source.erase(0, 3);
  direct::Lower lower;
  if (std::string(t->name)=="windows-x64"){
    wchar_t module[32768];
    auto size=GetModuleFileNameW(nullptr,module,32768);
    if(size && size<32768)lower.dataRuntimePath=(fs::path(module).parent_path()/L"nux-data-runtime.dll").wstring();
  }
  lower.tiny = tiny;
  lower.firmware = board != nullptr;
  lower.builder = cmd == L"builder-library";
  lower.library =
      lower.builder || cmd == L"library" || cmd == L"service-library";
  lower.allowLibrary = object || analyze;
  lower.portable = std::string(t->arch) == "WebAssembly";
  std::string ir;
  try {
    ir = lower.compile(source,t->machine != nullptr,
                       t->narrow || legacy || lower.portable || std::string(t->arch)=="ARM");
  } catch (const direct::SourceError& e) {
    if (!decorated() || e.token.offset==std::string::npos) throw;
    if (e.token.module.empty()) showSourceError(input,source,e);
    else showSourceError(e.token.module+".nux",lower.moduleSource(e.token.module),e);
    return 1;
  }
  if (legacy || mac) {

    std::string prefix = (mac || linux32) ? deviceIR : windowsIR;
    std::string runtime = mac ? macIR : linux32 ? linux32IR : win32IR;
    if (linux32 && lower.library) {
      auto start = runtime.find("define void @_start");
      runtime.erase(start,
                    runtime.find("define internal void @nux_exit") - start);
    }
    ir.replace(0, prefix.size(), runtime);
  }
  if (board) {
    std::string decl = "declare void @nux_exit(i32) noreturn nounwind";
    ir.replace(ir.find(decl), decl.size(), bootIR);
  }
  if (cmd == L"service-library") {
    if (!lower.exports.count("predict"))
      throw std::runtime_error("expected exported predict");
    auto &fn = lower.functions.at("predict");
    if (fn.args.size() != 1 || fn.args[0].type != "i32" || fn.result != "i32")
      throw std::runtime_error("predict must take i32 and return i32");
  }
  if (analyze) {
    if (cmd == L"inspect") {
      std::cout << "target " << t->name << "\n";
      for (auto &mod : lower.modules)
        std::cout << "use " << mod << "\n";
      for (auto &[name, type] : lower.aliases)
        std::cout << "type " << name << " = " << type << "\n";
      for (auto &[name, fields] : lower.records)
        std::cout << "struct " << name << " (" << fields.size() << " fields)\n";
      for (auto &[name, f] : lower.functions) {
        std::cout << (lower.exports.count(name) ? "export func " : "func ")
                  << name << "(";
        bool first = true;
        for (auto &a : f.args) {
          if (!first)
            std::cout << ", ";
          first = false;
          std::cout << (a.borrow == 2 ? "&mut "
                        : a.borrow    ? "&"
                                      : "")
                    << a.name;
          if (!a.type.empty())
            std::cout << ": " << a.type;
        }
        std::cout << ") -> " << (f.result.empty() ? "inferred" : f.result)
                  << "\n";
      }
    } else
      std::cout << "Checked " << input.filename() << "\n";
    return 0;
  }
  Scratch temp;
  LLVM llvm;
  auto obj = temp.dir / "app.obj", exe = temp.dir / "app.exe";
  llvm.object(*t, ir, obj, tiny);
  if (board) {
    buildMemoryRuntime(llvm, *t, temp.dir);
    linkFirmware(*board, llvm.bin, temp.dir, argv[3]);
    return 0;
  }
  if (mac && !object) {
    auto ld = llvm.bin / "lld.exe", stub = temp.dir / "libSystem.tbd";
    std::ofstream(stub, std::ios::binary) << R"(--- !tapi-tbd
tbd-version: 4
targets: [ x86_64-macos ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ x86_64-macos ]
    symbols: [ _write, __exit, dyld_stub_binder, _memcpy, _memset, _memmove ]
...
)";
    if (_wspawnl(_P_WAIT, ld.c_str(), quoted(ld).c_str(), L"-flavor", L"darwin",
                 L"-arch", L"x86_64", L"-platform_version", L"macos", L"10.9",
                 L"10.9", L"-e", L"_nux_start", L"-dead_strip",
                 quoted(obj).c_str(), quoted(stub).c_str(), L"-o",
                 quoted(exe).c_str(), nullptr))
      throw std::runtime_error("Mach-O link failed");
  } else if (linux32 && !object) {
    auto ld = llvm.bin / "lld.exe";
    if (_wspawnl(_P_WAIT, ld.c_str(), quoted(ld).c_str(), L"-flavor", L"gnu",
                 L"-m", L"elf_i386", L"-static", L"-s", L"-z", L"noexecstack",
                 L"-e", L"_start", quoted(obj).c_str(), L"-o",
                 quoted(exe).c_str(), nullptr))
      throw std::runtime_error(
          "Linux link failed. Check for unsupported runtime helpers");
  } else if (!object)
    llvm.link(*t, temp.dir, lower.library);
  if (run && limits.enabled)
    return limits.execute(exe);
  if (run)
    return static_cast<int>(
        _wspawnl(_P_WAIT, exe.c_str(), quoted(exe).c_str(), nullptr));
  fs::path ext = object          ? (t->machine ? ".obj" : ".o")
                 : mac           ? ".macho"
                 : linux32       ? ".elf"
                 : lower.library ? ".dll"
                                 : ".exe";
  fs::path output =
      argc == 4 ? fs::path(argv[3]) : input.replace_extension(ext);
  if (output.extension() != ext)
    throw std::runtime_error("expected " + ext.string() + " output");
  fs::copy_file(object ? obj : exe, output,
                fs::copy_options::overwrite_existing);
  return 0;
}
