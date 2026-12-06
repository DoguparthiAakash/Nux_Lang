// Isolate each backend so a failed target cannot abort the remaining builds.
static int allObjects(int argc, wchar_t **argv, bool tiny) {
  if (argc != 3 && argc != 4)
    throw std::runtime_error("object source.nux [output.o] --target unknown");
  fs::path source = fs::absolute(argv[2]);
  if (source.extension() != ".nux" || !fs::is_regular_file(source))
    throw std::runtime_error("expected an existing .nux source");
  fs::path base = argc == 4 ? fs::absolute(argv[3]) : source;
  if (argc == 4 && base.extension() != ".o" && base.extension() != ".obj")
    throw std::runtime_error("expected .o or .obj output name");
  auto stem = base.stem().wstring();
  if (stem.empty() || stem == L"." || stem == L".." ||
      stem.find_first_of(L":\t\r\n\"") != std::wstring::npos)
    throw std::runtime_error("invalid output name");
  auto root = base.parent_path() / (stem + L"_targets");
  wchar_t path[32768];
  auto len = GetModuleFileNameW(nullptr, path, 32768);
  if (!len || len >= 32768)
    throw std::runtime_error("cannot locate compiler");
  if (!fs::create_directory(root))
    throw std::runtime_error(
        "target folder already exists; choose a new output name");
  std::ofstream manifest;
  manifest.exceptions(std::ios::failbit | std::ios::badbit);
  manifest.open(root / "targets.tsv");
  manifest << "profile\ttriple\tcpu\tfeatures\tstatus\tfile\n";
  size_t success = 0;
  for (const auto &t : targets) {
    auto folder = root / t.name;
    auto file = folder / (stem + (t.machine ? L".obj" : L".o"));
    bool ok = false;
    std::cout << "[" << t.name << "] " << std::flush;
    try {
      if (!fs::create_directory(folder))
        throw std::runtime_error("target directory already exists");
      auto rc = _wspawnl(_P_WAIT, path, quoted(path).c_str(), L"object",
                         quoted(source).c_str(), quoted(file).c_str(),
                         L"--target", fs::path(t.name).c_str(),
                         tiny ? L"--tiny" : nullptr, nullptr);
      ok = rc == 0 && fs::is_regular_file(file) && fs::file_size(file) > 0;
      if (!ok && fs::is_regular_file(file))
        fs::remove(file);
    } catch (const std::exception &e) {
      std::cerr << e.what() << "\n";
    }
    success += ok;
    std::cout << (ok ? "ok" : "failed") << "\n";
    manifest << t.name << '\t' << t.triple << '\t' << t.cpu << '\t'
             << t.features << '\t' << (ok ? "ok" : "failed") << '\t';
    if (ok) {
      auto relative = file.lexically_relative(root).generic_u8string();
      manifest.write(reinterpret_cast<const char *>(relative.data()),
                     relative.size());
    }
    manifest << std::endl;
  }
  manifest.close();
  std::cout << success << "/" << std::size(targets) << " targets built. See "
            << reinterpret_cast<const char *>(
                   (root / "targets.tsv").u8string().c_str())
            << "\n";
  return success == std::size(targets) ? 0 : 1;
}
