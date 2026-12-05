// Check reproducibility before loading the new DLL in a separate process.
int verifyFrontend() {
  wchar_t buf[32768];
  auto len = GetModuleFileNameW(nullptr, buf, 32768);
  if (!len || len == 32768)
    throw std::runtime_error("cannot locate compiler");
  fs::path host(buf), dir = host.parent_path();
  Scratch tmp;
  auto source = tmp.dir / "frontend.nux";
  fs::copy_file(dir.parent_path() / "frontend.nux", source);
  auto build = [&](fs::path exe, fs::path output) {
    if (_wspawnl(_P_WAIT, exe.c_str(), quoted(exe).c_str(), L"library",
                 quoted(source).c_str(), quoted(output).c_str(), L"--tiny",
                 nullptr))
      throw std::runtime_error("frontend rebuild failed");
  };
  auto bytes = [](fs::path p) {
    std::ifstream f(p, std::ios::binary);
    if (!f)
      throw std::runtime_error("missing frontend binary");
    std::string data((std::istreambuf_iterator<char>(f)), {});
    if (data.empty() || data.size() != fs::file_size(p))
      throw std::runtime_error("incomplete frontend binary");
    return data;
  };
  auto reference = bytes(dir / "frontend.dll");
  build(host, tmp.dir / "frontend.dll");
  if (bytes(tmp.dir / "frontend.dll") != reference)
    throw std::runtime_error(
        "first rebuild differs; check frontend.nux and LLVM version");
  fs::copy_file(host, tmp.dir / "compiler.exe");
  build(tmp.dir / "compiler.exe", tmp.dir / "second.dll");
  if (bytes(tmp.dir / "second.dll") != reference)
    throw std::runtime_error("second rebuild differs");
  std::cout << "Two frontend rebuilds match the installed DLL ("
            << reference.size() << " bytes).\n";
  return 0;
}
