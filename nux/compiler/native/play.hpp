// Keep editing in the parent. Compilation and execution happen in child
// processes.
static int play() {
  Scratch temp;
  auto source = temp.dir / "play.nux";
  wchar_t buf[32768];
  DWORD count = GetModuleFileNameW(nullptr, buf, 32768);
  if (!count || count >= 32768)
    throw std::runtime_error("cannot locate compiler");
  fs::path compiler(buf);
  std::vector<std::string> lines;
  auto help = []() {
    std::cout
        << "Type a Nux program, then :run. Try :demo or = 2 + 3\n"
           ":check :run :show :replace N text :undo :clear :save file.nux "
           ":quit\n"
           ":undo removes the last line. :run starts from main every time.\n"
           "Run trusted code only. :quit discards unsaved changes.\n";
  };
  help();
  std::string line;
  while (std::cout << lines.size() + 1 << "> " << std::flush,
         std::getline(std::cin, line)) {
    try {
      if (line == ":quit")
        break;
      if (line == ":help") {
        help();
        continue;
      }
      if (line == ":clear") {
        lines.clear();
        continue;
      }
      if (line == ":undo") {
        if (!lines.empty())
          lines.pop_back();
        continue;
      }
      if (line.starts_with(":replace ")) {
        auto end = line.find(' ', 9);
        if (end == std::string::npos || end == 9 || end > 16 ||
            line.find_first_not_of("0123456789", 9) != end)
          throw std::runtime_error("use :replace N text");
        auto i = std::stoul(line.substr(9, end - 9));
        if (!i || i > lines.size())
          throw std::runtime_error("line number out of range");
        lines[i - 1] = line.substr(end + 1);
        continue;
      }
      if (line == ":demo") {
        if (!lines.empty())
          throw std::runtime_error("save and clear the buffer first");
        lines = {"use calendar;", "func main(){",
                 "    println(iso_weekday(2000,2,29));", "}"};
      }
      if (line == ":show" || line == ":demo") {
        for (size_t i = 0; i < lines.size(); ++i)
          std::cout << i + 1 << "  " << lines[i] << "\n";
        continue;
      }
      bool eval = line.starts_with("= ");
      if (!eval && !line.starts_with(":")) {
        lines.push_back(line);
        continue;
      }
      bool save = line.starts_with(":save ");
      if (!eval && !save && line != ":run" && line != ":check")
        throw std::runtime_error("unknown command. Try :help");
      if (!eval && lines.empty())
        throw std::runtime_error("empty buffer. Try :demo");
      {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(source, std::ios::binary);
        if (eval)
          out << "func main(){println(" << line.substr(2) << ");}\n";
        else
          for (auto &s : lines)
            out << s << '\n';
        out.close();
      }
      if (save) {
        fs::path dest = line.substr(6);
        if (dest.extension() != ".nux")
          throw std::runtime_error("choose a new .nux filename");
        if (!CopyFileW(source.c_str(), dest.c_str(), TRUE))
          throw std::runtime_error(
              "cannot save. Check permissions or choose a new filename");
        std::cout << "Saved " << dest << "\n";
        continue;
      }
      auto rc = _wspawnl(_P_WAIT, compiler.c_str(), quoted(compiler).c_str(),
                         line == ":check" ? L"check" : L"run",
                         quoted(source).c_str(), nullptr);
      if (rc)
        std::cout << "Failed (" << rc << "). Buffer kept.\n";
    } catch (const std::exception &e) {
      std::cerr << e.what() << "\n";
    }
  }
  return 0;
}
