// Load only the compiler's sibling DLL. No PATH or working-directory lookup.
struct Frontend {
  HMODULE module;
  int (*scan)(int, int, int);
  int (*precedence)(int, int);
  int (*widen)(int, int, int, int);
  template <class F> F symbol(const char *name) {
    auto p = GetProcAddress(module, name);
    if (!p)
      throw std::runtime_error("incomplete Nux frontend.dll");
    return reinterpret_cast<F>(p);
  }
  Frontend() {
    wchar_t buf[32768];
    auto n = GetModuleFileNameW(nullptr, buf, 32768);
    if (!n || n == 32768)
      throw std::runtime_error("cannot locate compiler");
    auto file = fs::path(buf).parent_path() / "frontend.dll";
    module =
        LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module)
      throw std::runtime_error(
          "missing or invalid frontend.dll beside compiler");
    if (symbol<int (*)()>("nx_frontend_version")() != 1)
      throw std::runtime_error("unsupported Nux frontend ABI");
    scan = symbol<decltype(scan)>("nx_scan");
    precedence = symbol<decltype(precedence)>("nx_precedence");
    widen = symbol<decltype(widen)>("nx_widen");
  }
  static Frontend &get() {
    static Frontend api;
    return api;
  }
};
