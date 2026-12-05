// Host adapter only. The loaded Nux builder decides the output format.
#define NOMINMAX
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <process.h>
#include <set>
#include <vector>
#include <windows.h>
namespace fs = std::filesystem;
using P = fs::path;
using S = std::string;
void require(bool ok, const char *msg) {
  if (!ok)
    throw std::runtime_error(msg);
}
std::wstring quote(P p) {
  auto s = p.wstring();
  require(s.find(L'"') == s.npos, "invalid path");
  return L"\"" + s +
         std::wstring(s.size() - (s.find_last_not_of(L'\\') + 1), L'\\') +
         L"\"";
}
struct Scratch {
  P dir;
  explicit Scratch(P parent)
      : dir(parent / ("nux-builder-" + std::to_string(GetCurrentProcessId()) +
                      "-" + std::to_string(GetTickCount64()))) {
    require(fs::create_directory(dir), "cannot create scratch directory");
  }
  ~Scratch() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
};
struct Entry {
  P file;
  S name;
  uint64_t size, tag = 0;
};
struct Less {
  bool operator()(const std::wstring &a, const std::wstring &b) const {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) ==
           CSTR_LESS_THAN;
  }
};
void ordinary(P p) {
  auto attr = GetFileAttributesW(p.c_str());
  require(attr != INVALID_FILE_ATTRIBUTES &&
              !(attr & FILE_ATTRIBUTE_REPARSE_POINT),
          "links and reparse points are not supported");
}
struct Files {
  std::vector<Entry> entries;
  S data;
  bool loaded = false;
  uint64_t pos = 0;
  std::ofstream out;
  Files(P source, P output) {
    std::set<std::wstring, Less> seen;
    for (auto &item : fs::recursive_directory_iterator(source)) {
      ordinary(item.path());
      auto rel = item.path().lexically_relative(source);
      require(seen.insert(rel.wstring()).second,
              "case-insensitive path collision");
      auto leaf = rel.filename().wstring();
      require(leaf.back() != L'.' && leaf.back() != L' ' &&
                  leaf.find_first_of(L"<>:\"|?*") == leaf.npos,
              "invalid Windows filename");
      if (item.is_directory())
        continue;
      require(item.is_regular_file() && item.file_size() <= 128 * 1024 * 1024,
              "expected regular files up to 128 MiB");
      auto u = rel.generic_u8string();
      S name(u.begin(), u.end());
      require(!name.empty() && name.size() < 65535 && entries.size() < 65534,
              "input size limit exceeded");
      entries.push_back({item.path(), name, item.file_size()});
    }
    std::sort(entries.begin(), entries.end(),
              [](const Entry &a, const Entry &b) { return a.name < b.name; });
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(output, std::ios::binary);
  }
  void write(const char *p, size_t n) {
    require(pos + n < UINT32_MAX, "output exceeds ZIP32 limit");
    out.write(p, n);
    pos += n;
  }
  uint64_t io(int op, uint32_t index, uint64_t value) {
    switch (op) {
    case 0:
      return entries.size();
    case 1:
      return entries.at(index).name.size();
    case 2:
      return entries.at(index).size;
    case 3: {
      auto &item = entries.at(index);
      ordinary(item.file);
      std::ifstream f(item.file, std::ios::binary);
      data.resize(item.size);
      require(bool(f.read(data.data(), data.size())) && f.peek() == EOF &&
                  !f.bad(),
              "file changed size or cannot be read");
      loaded = true;
      break;
    }
    case 4: {
      require(loaded && index < data.size(), "invalid file offset");
      uint64_t word = 0;
      memcpy(&word, data.data() + index,
             std::min<size_t>(8, data.size() - index));
      return word;
    }
    case 5: {
      auto &name = entries.at(index).name;
      write(name.data(), name.size());
      break;
    }
    case 6:
      require(loaded, "no loaded file");
      write(data.data(), data.size());
      break;
    case 7:
      require(index == 1 || index == 2 || index == 4 || index == 8,
              "invalid word width");
      write((char *)&value, index);
      break;
    case 8:
      return pos;
    case 9:
      entries.at(index).tag = value;
      break;
    case 10:
      return entries.at(index).tag;
    case 11:
      return (unsigned char)entries.at(index).name.at(value);
    default:
      throw std::runtime_error("unknown builder operation");
    }
    return 0;
  }
};
static Files *files;
uint64_t callback(int op, uint32_t i, uint64_t v) noexcept {
  try {
    return files->io(op, i, v);
  } catch (const std::exception &e) {
    std::cerr << "builder I/O: " << e.what() << "\n";
    ExitProcess(1);
  }
}
int wmain(int argc, wchar_t **argv) try {
  if (argc == 4 && std::wstring(argv[1]) == L"--worker") {
    P work = argv[3];
    Files tree(argv[2], work / "output");
    files = &tree;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    HMODULE dll = LoadLibraryExW((work / "builder.dll").c_str(), nullptr,
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
    require(dll, "cannot load Nux builder");
    auto init =
        (void (*)(decltype(&callback)))GetProcAddress(dll, "nux_builder_init");
    auto build = (int (*)())GetProcAddress(dll, "nx_build");
    require(init && build, "invalid builder ABI");
    init(callback);
    require(build() == 0, "builder rejected input");
    tree.out.close();
    std::cout << tree.entries.size() << " files, " << tree.pos << " bytes\n";
    return 0;
  }
  bool pack = argc == 4 && std::wstring(argv[1]) == L"pack";
  require(pack || (argc == 5 && std::wstring(argv[1]) == L"builder"),
          "usage: pack folder new.zip | builder script.nux folder new-output");
  wchar_t buf[32768];
  auto len = GetModuleFileNameW(nullptr, buf, 32768);
  require(len && len < 32768, "cannot locate builder");
  P exe = fs::canonical(buf), sdk = exe.parent_path() / "native",
    compiler = sdk / "out/nux.exe";
  P script = pack ? sdk / "pack.nux" : fs::canonical(argv[2]);
  ordinary(argv[argc - 2]);
  P source = fs::canonical(argv[argc - 2]),
    output = fs::absolute(argv[argc - 1]);
  require(fs::is_directory(source) && !fs::exists(output) &&
              !output.filename().empty() &&
              output.filename().wstring().find(L':') == std::wstring::npos,
          "expected a directory and a new output file");
  require(!pack || output.extension() == ".zip", "expected .zip output");
  P parent = fs::canonical(output.parent_path());
  for (P p = parent;; p = p.parent_path()) {
    require(!fs::equivalent(p, source), "output must be outside input tree");
    if (p == p.parent_path())
      break;
  }
  Scratch work(parent);
  if (pack)
    _wputenv_s(L"BONFORT_MODULES", L"");
  require(!_wspawnl(_P_WAIT, compiler.c_str(), quote(compiler).c_str(),
                    L"builder-library", quote(script).c_str(),
                    quote(work.dir / "builder.dll").c_str(), L"--tiny",
                    nullptr),
          "builder compilation failed");
  require(!_wspawnl(_P_WAIT, exe.c_str(), quote(exe).c_str(), L"--worker",
                    quote(source).c_str(), quote(work.dir).c_str(), nullptr),
          "builder failed; output not published");
  require(MoveFileExW((work.dir / "output").c_str(), output.c_str(),
                      MOVEFILE_WRITE_THROUGH),
          "cannot publish output");
  return 0;
} catch (const std::exception &e) {
  std::cerr << "nux builder: " << e.what() << "\n";
  return 1;
}
