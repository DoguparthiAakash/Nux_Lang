#include "host_common.hpp"
#include <fcntl.h>
#include <io.h>
#include <sstream>
#include <toml.hpp>
P sdk, framework, engine, compiler, llvm, root, frozen;
static void plainEntry(const P&);
std::map<S, P> bundled;
using Args = std::vector<P>;
struct Work {
  P dir;
  Work(P parent = fs::temp_directory_path()) {
    fs::create_directories(parent);
    dir = parent / ("nux-work-" + std::to_string(GetCurrentProcessId()) + "-" +
                    std::to_string(GetTickCount64()));
    require(fs::create_directory(dir), "temporary directory exists");
  }
  ~Work() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
};
void put(P file, const S &data) {
  Work tmp(file.parent_path());
  auto from = tmp.dir / "new";
  std::ofstream f(from, std::ios::binary);
  f.write(data.data(), data.size());
  f.close();
  require(bool(f) && MoveFileExW(from.c_str(), file.c_str(),
                                 MOVEFILE_REPLACE_EXISTING),
          "cannot write " + utf(file));
}
int run(P exe, Args args) {
  args.insert(args.begin(), exe);
  std::vector<std::wstring> strings;
  for (auto p : args) {
    auto s = p.wstring();
    require(s.find(L'"') == s.npos, "invalid argument");
    auto last = s.find_last_not_of(L'\\');
    strings.push_back(L"\"" + s + std::wstring(s.size() - (last + 1), L'\\') +
                      L"\"");
  }
  std::vector<const wchar_t *> raw;
  for (auto &s : strings)
    raw.push_back(s.c_str());
  raw.push_back(nullptr);
  std::cout.flush();
  int rc = (int)_wspawnv(_P_WAIT, exe.c_str(), raw.data());
  require(rc != -1, "cannot start " + utf(exe));
  return rc;
}
S normalize(S s) {
  if (s.starts_with("\xef\xbb\xbf"))
    s.erase(0, 3);
  S out;
  for (size_t i = 0; i < s.size(); ++i)
    if (s[i] != '\r' || s[i + 1] != '\n')
      out += s[i];
  return out;
}
J parse(P file) {
  auto table = toml::parse(normalize(read(file)));
  std::ostringstream out;
  out << toml::json_formatter{table};
  return J::parse(out.str());
}
S value(const J &j) {
  if (!j.is_object())
    return j.dump();
  S out;
  for (auto &[k, v] : j.items()) {
    if (!out.empty())
      out += ", ";
    out += ident(k) + " = " + value(v);
  }
  return "{ " + out + " }";
}
S render(const J &j) {
  S out;
  for (auto &[section, fields] : j.items()) {
    if (!out.empty())
      out += "\n";
    out += "[" + ident(section) + "]\n";
    for (auto &[k, v] : fields.items())
      out += ident(k) + " = " + value(v) + "\n";
  }
  return out;
}
J meta(J m) {
  auto p = m.at("package");
  J r = {{"name", p.at("name")},
         {"version", p.at("version")},
         {"mode", "console"},
         {"width", 640},
         {"height", 400}};
  if (m.contains("nuxe")) {
    for (auto &[k, v] : m["nuxe"].items()) {
      require(k == "mode" || k == "width" || k == "height",
              "invalid window setting");
      r[k] = v;
    }
  }
  metadata(r);
  return r;
}
J validate(J m) {
  auto p = m.at("package");
  S kind = p.at("kind");
  require(p.size() == 3 && (kind == "builder" || kind == "app" ||
                            kind == "lib" || kind == "native"),
          "invalid package");
  for (auto &[k, v] : m.items())
    require(k == "package" || k == "nuxe" || k == "dependencies",
            "unknown section");
  if (!m.contains("dependencies"))
    m["dependencies"] = J::object();
  require(m["dependencies"].is_object(), "invalid dependencies");
  require(kind == "app" ? m["dependencies"].contains("nuxe")
                        : !m.contains("nuxe"),
          "invalid framework configuration");
  meta(m);
  return m;
}
size_t charEnd(const S &s, size_t i) {
  size_t end = i + (i + 1 < s.size() && s[i + 1] == '\\' ? 3 : 2);
  require(end < s.size() && s[end] == '\'', "expected one quoted character");
  return end;
}
std::set<S> imports(const S &s, const J *deps = nullptr) {
  // Strip literals and comments before matching import declarations.
  S code;
  bool quote = false, comment = false;
  for (size_t i = 0; i < s.size(); ++i) {
    char c = s[i];
    if (!comment && !quote && c == '\'') {
      i = charEnd(s, i);
      code += ' ';
      continue;
    }
    if (c == '\n')
      comment = false;
    if (!comment && c == '"')
      quote = !quote;
    if (!quote && c == '#')
      comment = true;
    code += quote || comment || c == '"' ? ' ' : c;
  }
  std::regex pattern(R"(\buse\s+([A-Za-z_]\w*)(?:\s+as\s+[A-Za-z_]\w*)?\s*;)");
  std::set<S> names;
  for (std::sregex_iterator i(code.begin(), code.end(), pattern), end; i != end;
       ++i)
    names.insert((*i)[1]);
  static const std::regex compact(
      R"(\b(from\s*\.\s*std\s*:\s*:\s*)?use\s*<\s*([A-Za-z_]\w*)\s*>\s*(?:as\s*<\s*[A-Za-z_]\w*\s*>\s*)?;)");
  for (std::sregex_iterator i(code.begin(), code.end(), compact), end; i != end;
       ++i) {
    S n = (*i)[2];
    if ((*i)[1].matched && deps) {
      require(deps->contains(n), "undeclared import " + n);
      require(deps->at(n).is_string(),
              "from.std requires a bundled dependency: " + n);
    }
    names.insert(n);
  }
  return names;
}
J names(const J &deps) {
  J a = J::array();
  for (auto &[n, v] : deps.items())
    a.push_back(n);
  return a;
}
struct Project {
  J m, lock, previous;
  S name, kind;
  std::map<S, S> modules;
  std::set<S> visiting;
  Project(J manifest, bool refresh = false)
      : m(validate(frozen.empty()?manifest:parse(frozen/"Bonfort.toml"))), name(m["package"]["name"]),
        kind(m["package"]["kind"]) {
    lock = {{"lock", {{"format", 1}, {"direct", names(m["dependencies"])}}},
            {"modules", J::object()}};
    if(!frozen.empty()){
      for(auto key:{"Bonfort.toml","Bonfort.lock","modules","seal"})plainEntry(frozen/key);
      require(read(frozen/"seal",128)==hex(hash(read(frozen/"Bonfort.toml")))+hex(hash(read(frozen/"Bonfort.lock"))),"environment metadata checksum mismatch");
      lock=parse(frozen/"Bonfort.lock");
      require(lock.at("lock").at("format")==1 && lock.at("lock").at("direct")==names(m["dependencies"]),"invalid environment lock");
      for(auto& [n,entry]:lock.at("modules").items()){
        auto file=frozen/"modules"/(ident(n)+".nux");plainEntry(file);
        S data=read(file);require(hex(hash(data))==entry.at("sha256").get<S>(),"environment package checksum mismatch: "+n);
        modules[n]=std::move(data);
      }
      for(auto& file:fs::directory_iterator(frozen/"modules"))
        require(file.path().extension()==".nux" && modules.count(utf(file.path().stem())),"unexpected file in environment");
      return;
    }
    if (!refresh && fs::is_regular_file(root / "Bonfort.lock"))
      previous = parse(root / "Bonfort.lock").at("modules");
    visit(m["dependencies"], root);
    require(kind != "builder" ||
                (modules.count("builder") && !modules.count("nuxe")),
            "builder framework required; Nuxe unsupported");
    require(kind != "native" || !modules.count("nuxe"),
            "framework requires app project");
  }
  void visit(J deps, P parent) {
    for (auto &[n, spec] : deps.items()) {
      ident(n);
      require(n != name && visiting.size() < 64 && !visiting.count(n),
              "dependency cycle or excessive depth");
      S data, version = "1.0.0", origin = "bundled";
      J children = J::object();
      P folder = parent;
      if (spec.is_string()) {
        require(spec == version && bundled.count(n),
                "unknown library or version: " + n);
        data = normalize(read(bundled.at(n)));
        if (previous.contains(n) && previous.at(n).at("source") == "bundled") {
          S digest = previous.at(n).at("sha256");
          require(digest.size() == 64 &&
                      digest.find_first_not_of("0123456789abcdef") == S::npos,
                  "invalid locked hash for " + n);
          if (hex(hash(data)) != digest) {
            auto archived = sdk / "compat" / digest / (n + ".nux");
            require(fs::is_regular_file(archived),
                    "stale lockfile: missing locked revision of " + n);
            data = normalize(read(archived));
            require(hex(hash(data)) == digest,
                    "corrupt SDK library snapshot: " + n);
          }
        }
        for (auto key : imports(data))
          children[key] = version;
      } else {
        // A newly bundled ordinary library must not displace an explicit path
        // dependency.
        require(n != "builder" && n != "nuxe" && spec.size() == 1,
                "invalid local dependency");
        folder = fs::canonical(parent / path(spec.at("path")));
        auto local = validate(parse(folder / "Bonfort.toml"));
        require(local["package"]["name"] == n &&
                    local["package"]["kind"] == "lib",
                "invalid local library " + n);
        version = local["package"]["version"];
        children = local["dependencies"];
        origin = utf(fs::relative(folder, root));
        std::replace(origin.begin(), origin.end(), '\\', '/');
        data = normalize(read(folder / "src/lib.nux"));
        for (auto key : imports(data, &children))
          require(children.contains(key), "undeclared import " + key);
      }
      J entry = {{"version", version},
                 {"source", origin},
                 {"dependencies", names(children)},
                 {"sha256", hex(hash(data))}};
      if (modules.count(n)) {
        require(lock["modules"][n] == entry, "dependency conflict " + n);
        continue;
      }
      visiting.insert(n);
      visit(children, folder);
      visiting.erase(n);
      lock["modules"][n] = entry;
      modules[n] = data;
    }
  }
  void verify() {
    require(parse((frozen.empty()?root:frozen) / "Bonfort.lock") == lock,
            "stale lockfile; review dependencies before bonfort lock");
  }
  void save(bool manifest = true) {
    if (manifest)
      put(root / "Bonfort.toml", render(m));
    put(root / "Bonfort.lock", render(lock));
  }
  P source() { return root / "src" / (kind == "lib" ? "lib.nux" : "main.nux"); }
  bool portable() { return kind == "app" || modules.count("nuxe"); }
  void snapshot(P dir, bool test) {
    fs::create_directories(dir);
    for (auto &[n, s] : modules)
      put(dir / (n + ".nux"), s);
    if (test && kind == "lib")
      put(dir / (name + ".nux"), normalize(read(source())));
    require(_wputenv_s(L"BONFORT_MODULES", dir.c_str()) == 0,
            "module environment failed");
  }
  void build(S cmd, bool tiny, bool headless, P test = {}) {
    verify();
    bool library = kind == "lib" && test.empty();
    require(!library || cmd != "run", "cannot run library");
    S code = read(test.empty() ? source() : test);
    for (auto n : imports(code, &m["dependencies"]))
      require(m["dependencies"].contains(n) ||
                  (kind == "lib" && !test.empty() && n == name),
              "undeclared import " + n);
    if (library)
      code += "\nfunc main(){}\n";
    Work tmp(root / ".bonfort");
    P work = tmp.dir;
    snapshot(work / "modules", !test.empty());
    put(work / "main.nux", code);
    bool analyze = cmd == "check" || cmd == "inspect";
    bool building = kind == "builder" && test.empty();
    P obj = work / (building ? "app.dll" : portable() ? "app.o" : "app.exe");
    Args args = {analyze      ? cmd
                 : building   ? "builder-library"
                 : portable() ? "object"
                              : "build",
                 work / "main.nux"};
    if (!analyze)
      args.push_back(obj);
    if (tiny || building)
      args.push_back("--tiny");
    if (portable())
      args.insert(args.end(), {"--target", "wasm32-nuxe"});
    require(!run(compiler, args), "compilation failed");
    if (analyze || library)
      return;
    P target = (frozen.empty()?root:frozen) / "target";
    if (!test.empty())
      target /= "tests";
    P product = target / (test.empty() ? path(name) : test.stem());
    product += building ? ".dll" : portable() ? ".nuxe" : ".exe";
    if (portable()) {
      J settings = meta(m);
      S imports = "nux_exit\nnux_write\nnux_alloc\nnux_free\n";
      if (settings["mode"] == "window")
        imports += "nux_app_call\nnux_app_text\n";
      put(work / "imports.txt", imports);
      require(
          !run(llvm / "lld.exe",
               {"-flavor", "wasm", "--no-entry", "--export=nux_start",
                "--export-memory", "--export=__heap_base", "--strip-all",
                "--max-memory=33554432",
                L"--allow-undefined-file=" + (work / "imports.txt").wstring(),
                obj, "-o", work / "app.wasm"}),
          "portable linker failed");
      put(product, pack(settings, read(work / "app.wasm")));
    } else
      put(product, read(obj, 128 << 20));
    if (cmd == "run" || cmd == "test") {
      Args opts = {product};
      if (headless || cmd == "test")
        opts.push_back("--headless");
      require(!(portable() ? run(engine, opts) : run(product, {})),
              "application failed");
    } else
      std::cout << utf(product) << "\n";
  }
};

struct Capture {
  int saved[2];
  Capture(P file) {
    std::cout.flush();
    std::cerr.flush();
    int fd = _wopen(file.c_str(), _O_CREAT | _O_TRUNC | _O_WRONLY, 0600);
    require(fd >= 0, "cannot capture diagnostics");
    for (int i = 0; i < 2; ++i) {
      saved[i] = _dup(i + 1);
      _dup2(fd, i + 1);
    }
    _close(fd);
  }
  ~Capture() {
    for (int i = 0; i < 2; ++i) {
      _dup2(saved[i], i + 1);
      _close(saved[i]);
    }
  }
};
int doctor(bool json) {
  J report = J::array();
  bool good = true;
  auto probe = [&](S name, auto fn) {
    try {
      report.push_back({{"name", name}, {"ok", true}, {"detail", fn()}});
    } catch (const std::exception &e) {
      good = false;
      report.push_back({{"name", name}, {"ok", false}, {"detail", e.what()}});
    }
  };
  Work tmp;
  probe("native compiler and LLVM", [&]() {
    put(tmp.dir / "probe.nux", "func main(){let n=7;assert(n==7);}");
    Capture log(tmp.dir / "log");
    require(!run(compiler, {"run", tmp.dir / "probe.nux", "--tiny"}),
            "check NUX_COMPILER and NUX_LLVM_BIN");
    return utf(compiler);
  });
  probe("portable linker", [&]() {
    Capture log(tmp.dir / "log");
    require(!run(llvm / "lld.exe", {"-flavor", "wasm", "--version"}),
            "linker failed");
    return utf(llvm);
  });
  probe("native Nuxe", [&]() {
    Capture log(tmp.dir / "log");
    require(!run(engine, {sdk / "orbit.nuxe", "--headless"}),
            "check nuxe.exe and wasmtime.dll");
    return S("Win32 / Wasmtime");
  });
  if (!root.empty())
    probe("project", [&]() {
      Project p(parse(root / "Bonfort.toml"));
      p.verify();
      for (auto n : imports(read(p.source()), &p.m["dependencies"]))
        require(p.m["dependencies"].contains(n), "undeclared import " + n);
      return utf(root);
    });
  if (json)
    std::cout << report.dump(2) << "\n";
  else
    for (auto r : report)
      std::cout << (r["ok"] == true ? "PASS " : "FAIL ") << r["name"].get<S>()
                << " - " << r["detail"].get<S>() << "\n";
  return !good;
}
S format(S data) {
  std::istringstream stream(normalize(data));
  S line, out;
  int depth = 0;
  while (std::getline(stream, line)) {
    auto first = line.find_first_not_of(" \t");
    if (first == S::npos) {
      out += "\n";
      continue;
    }
    line = line.substr(first, line.find_last_not_of(" \t") - first + 1);
    int indent = depth - (line[0] == '}');
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
      char c = line[i];
      if (!quoted && c == '\'') {
        i = charEnd(line, i);
        continue;
      }
      if (c == '"')
        quoted = !quoted;
      if (!quoted && c == '#')
        break;
      if (!quoted)
        depth += (c == '{') - (c == '}');
      require(depth >= 0 && depth < 256,
              "unbalanced braces or excessive nesting");
    }
    require(!quoted && line.find('\r') == S::npos && indent >= 0,
            "ambiguous source");
    out += S(indent * 4, ' ') + line + "\n";
  }
  require(!depth, "unbalanced braces");
  out.resize(out.find_last_not_of('\n') + 1);
  return out + "\n";
}
S repair(P file, S code) {
  Work tmp;
  Args args = {"check", tmp.dir / "check.nux"};
  S suffix;
  if (!root.empty()) {
    Project p(parse(root / "Bonfort.toml"));
    p.verify();
    bool test = fs::absolute(file) != p.source();
    p.snapshot(tmp.dir / "modules", test);
    if (!test && p.kind == "lib")
      suffix = "\nfunc main(){}";
    if (p.portable())
      args.insert(args.end(), {"--target", "wasm32-nuxe"});
  }
  for (int attempt = 0; attempt <= 8; ++attempt) {
    put(args[1], code + suffix);
    {
      Capture log(tmp.dir / "log");
      if (!run(compiler, args))
        return code;
    }
    S err = read(tmp.dir / "log");
    std::smatch match;
    require(std::regex_match(
                err, match, std::regex(R"(nux: line ([0-9]+): expected ;\s*)")),
            err);
    int row = std::stoi(match[1]) - 2;
    require(row >= 0, err);
    size_t start = 0;
    while (row--) {
      start = code.find('\n', start) + 1;
      require(start, err);
    }
    size_t end = code.find('\n', start);
    require(end != S::npos, err);
    S line = code.substr(start, end - start);
    require(
        std::regex_match(
            line,
            std::regex(
                R"(\s*(let |var |const |return |[A-Za-z_]\w*\()[^#";{}]*[\w)\]])")),
        err);
    code.insert(end, ";");
  }
  throw std::runtime_error("too many missing semicolons");
}
int edits(Args files, bool fix, bool apply) {
  if (files.empty()) {
    require(!root.empty(), "no project");
    for (auto dir : {"src", "tests"})
      if (fs::exists(root / dir))
        for (auto f : fs::recursive_directory_iterator(root / dir)) {
          require(!(GetFileAttributesW(f.path().c_str()) &
                    FILE_ATTRIBUTE_REPARSE_POINT),
                  "linked source refused");
          if (f.path().extension() == ".nux")
            files.push_back(f.path());
        }
  }
  require(!files.empty(), "no sources");
  std::map<P, std::pair<S, S>> changes;
  for (auto file : files) {
    require(file.extension() == ".nux" && !fs::is_symlink(file),
            "expected .nux file");
    S before = read(file), after = format(before);
    if (fix)
      after = repair(file, after);
    if (before.find("\r\n") != S::npos) {
      S win;
      for (char c : after) {
        if (c == '\n')
          win += '\r';
        win += c;
      }
      after = win;
    }
    if (before != after)
      changes[file] = {before, after};
  }
  for (auto &[file, pair] : changes) {
    auto &[before, after] = pair;
    if (apply) {
      require(read(file) == before, "file changed");
      put(fs::absolute(file), after);
      std::cout << "formatted " << utf(file) << "\n";
    } else
      std::cout << "--- " << utf(file) << "\n"
                << normalize(before) << "\n+++ proposed\n"
                << normalize(after);
  }
  if (changes.empty())
    std::cout << "Formatting is clean.\n";
  return !fix && !apply && !changes.empty();
}
#include "project_store.hpp"
int wmain(int argc, wchar_t **argv) try {
  wchar_t buf[32768];
  auto len = GetModuleFileNameW(nullptr, buf, 32768);
  require(len && len < 32768, "missing installation");
  P base = fs::canonical(P(buf).parent_path());
  sdk = base / "native";
  framework = base / "bonfort";
  engine = base / "nuxe.exe";
  compiler = _wgetenv(L"NUX_COMPILER") ? P(_wgetenv(L"NUX_COMPILER"))
                                       : sdk / "out/nux.exe";
  llvm =
      _wgetenv(L"NUX_LLVM_BIN") ? P(_wgetenv(L"NUX_LLVM_BIN")) : base / "llvm";
  if (!_wgetenv(L"NUX_LLVM_BIN") && !fs::exists(llvm))
    llvm = P(_wgetenv(L"ProgramFiles")) / "LLVM/bin";
  _wputenv_s(L"NUX_LLVM_BIN", llvm.c_str());
  for (auto folder : {sdk / "stdlib", framework / "framework"})
    for (auto file : fs::directory_iterator(folder))
      if (file.path().extension() == ".nux")
        bundled[utf(file.path().stem())] = file.path();
  for (P p = fs::current_path();; p = p.parent_path()) {
    if (fs::exists(p / "Bonfort.toml")) {
      root = p;
      break;
    }
    if (p == p.parent_path())
      break;
  }
  S cmd = argc > 1 ? utf(argv[1]) : "help";
  Args args;
  for (int i = 2; i < argc; ++i)
    args.emplace_back(argv[i]);
  if(cmd=="history")return historyCLI(args);
  if((cmd=="env" && !args.empty()) || cmd=="pkg")return projectEnv(cmd,args,base);
  auto active=_wgetenv(L"NUX_ENV_NAME"),owner=_wgetenv(L"NUX_ENV_ROOT");
  if(active && *active && owner && !root.empty() && cmd!="new" && fs::exists(P(owner)) && fs::equivalent(root,P(owner))){
    frozen=root/".bonfort"/"envs"/ident(utf(active));plainEntry(frozen);
    require(cmd!="add" && cmd!="remove" && cmd!="lock","pinned environment; exit the environment before editing dependencies");
  }
  auto take = [&](S flag) {
    auto it = std::find(args.begin(), args.end(), path(flag));
    if (it == args.end())
      return false;
    args.erase(it);
    return true;
  };
  auto option = [&](S flag) -> P {
    auto it = std::find(args.begin(), args.end(), path(flag));
    if (it == args.end())
      return {};
    require(it + 1 != args.end(), "missing option value");
    P v = *(it + 1);
    args.erase(it, it + 2);
    return v;
  };
  auto count = [&](int n) {
    require(args.size() == n, "unexpected arguments for " + cmd);
  };
  if (cmd == "help" || cmd == "--help") {
    std::cout
        << "Bonfort native\nnew NAME [--lib | --window | --nuxe | "
           "--builder]\nadd NAME "
           "[--path DIR] | remove NAME | list | tree | lock | env\nbuild | run "
           "| check | test | inspect | doctor | fmt | fix\n";
    return 0;
  }
  if (cmd == "doctor") {
    bool json = take("--json");
    count(0);
    return doctor(json);
  }
  if (cmd == "list") {
    count(0);
    for (auto &[n, p] : bundled)
      std::cout << n << "\n";
    return 0;
  }
  if (cmd == "fix" || cmd == "fmt") {
    bool fix = cmd == "fix", apply = fix ? take("--apply") : !take("--check");
    require(args.size() <= 1, "expected optional file");
    return edits(args, fix, apply);
  }
  if (cmd == "new") {
    bool builder = take("--builder");
    bool lib = take("--lib"), window = take("--window"), app = take("--nuxe");
    count(1);
    require(builder + lib + window + app <= 1, "conflicting modes");
    root = fs::absolute(args[0]).lexically_normal();
    S n = ident(utf(root.filename()));
    require(!bundled.count(n), "reserved name");
    J m = {{"package",
            {{"name", n},
             {"version", "0.1.0"},
             {"kind", lib             ? "lib"
                      : app || window ? "app"
                                      : "native"}}},
           {"dependencies", J::object()}};
    if (builder) {
      m["package"]["kind"] = "builder";
      m["dependencies"]["archive"] = "1.0.0";
    }
    if (app || window) {
      m["dependencies"]["nuxe"] = "1.0.0";
      m["nuxe"] = {{"mode", window ? "window" : "console"},
                   {"width", 640},
                   {"height", 400}};
    }
    if (window)
      for (auto k : {"canvas", "wireframe", "animation"})
        m["dependencies"][k] = "1.0.0";
    Project p(m);
    require(fs::create_directories(root), "destination exists");
    put(p.source(), builder  ? read(sdk / "pack.nux")
                    : lib    ? "func " + n + "_answer() -> int { return 42; }\n"
                    : window ? read(framework / "window.nux")
                             : "func main(){ println(\"Hello from Nux\"); }\n");
    put(root / "tests/smoke.nux",
        lib ? "use " + n + "; func main(){assert(" + n + "_answer()==42);}\n"
            : "func main(){assert(2+2==4);}\n");
    put(root / ".gitignore", "/target/\n/.bonfort/\n");
    p.save();
    std::cout << utf(root) << "\n";
    return 0;
  }
  bool tiny = take("--tiny"), headless = cmd == "run" && take("--headless");
  bool list = cmd == "test" && take("--list");
  S filter = cmd == "test" ? utf(option("--filter")) : "";
  if (cmd == "inspect" && !args.empty()) {
    count(1);
    S blob = read(args[0]);
    auto b = unpack(blob);
    std::cout << J({{"metadata", b.meta},
                    {"sha256", hex(hash(blob))},
                    {"wasm_bytes", b.wasm.size()}})
                     .dump(2)
              << "\n";
    return 0;
  }
  if (cmd == "test" && !args.empty()) {
    count(1);
    P f = fs::canonical(args[0]);
    require(f.extension() == ".nux" && utf(f.stem()).find(filter) != S::npos,
            "no matching test");
    if (list) {
      std::cout << utf(f) << "\n";
      return 0;
    }
    require(frozen.empty() || f.parent_path()==root/"tests","environment test file must belong to this project");
    if (!root.empty() && f.parent_path() == root / "tests")
      Project(parse(root / "Bonfort.toml")).build(cmd, tiny, true, f);
    else {
      Args opts = {"run", f};
      if (tiny)
        opts.push_back("--tiny");
      require(!run(compiler, opts), "test failed");
    }
    std::cout << "passed " << utf(f) << "\n";
    return 0;
  }
  require(!root.empty(), "no Bonfort.toml found");
  J m = validate(parse(root / "Bonfort.toml"));
  if (cmd == "add" || cmd == "remove") {
    P local = cmd == "add" ? option("--path") : P();
    count(1);
    S n = ident(utf(args[0]));
    if (cmd == "remove")
      require(m["dependencies"].erase(n), "dependency missing");
    else {
      if (n == "nuxe" && m["package"]["kind"] == "native") {
        m["package"]["kind"] = "app";
        m["nuxe"] = {{"mode", "console"}};
      }
      if (local.empty())
        m["dependencies"][n] = "1.0.0";
      else
        m["dependencies"][n] = {
            {"path", utf(fs::relative(fs::canonical(local), root))}};
    }
    Project(m).save();
    return 0;
  }
  if (cmd == "builder" || (cmd == "run" && m["package"]["kind"] == "builder")) {
    require(m["package"]["kind"] == "builder" && args.size() == 2,
            "builder project expects input directory and new output path");
    Project project(m);
    project.verify();
    auto code = read(project.source());
    for (auto n : imports(code, &m["dependencies"]))
      require(m["dependencies"].contains(n), "undeclared import " + n);
    Work work;
    project.snapshot(work.dir / "modules", false);
    put(work.dir / "main.nux", code);
    return run(base / "nux-builder.exe",
               {"builder", work.dir / "main.nux", args[0], args[1]});
  }
  count(0);
  Project p(m, cmd == "lock");
  if (cmd == "tree") {
    std::cout << render(p.lock);
    return 0;
  }
  if (cmd == "lock") {
    p.save(false);
    return 0;
  }
  if (cmd == "env") {
    p.verify();
    fs::create_directories(root / ".bonfort");
    std::cout << "Native isolated module environment " << utf(root / ".bonfort")
              << "\n";
    return 0;
  }
  require(cmd == "check" || cmd == "inspect" || cmd == "run" ||
              cmd == "build" || cmd == "test",
          "unknown command");
  if (cmd == "inspect")
    std::cout << render(m);
  if (cmd != "test")
    p.build(cmd, tiny, headless);
  if (cmd == "test" || cmd == "check") {
    std::set<P> tests;
    if (fs::exists(root / "tests"))
      for (auto f : fs::directory_iterator(root / "tests"))
        if (f.path().extension() == ".nux" &&
            utf(f.path().stem()).find(filter) != S::npos)
          tests.insert(f.path());
    require(cmd != "test" || !tests.empty(), "no matching tests");
    int failed = 0;
    for (auto f : tests) {
      std::cout << utf(f.filename()) << "\n";
      if (!list)
        try {
          p.build(cmd, tiny, true, f);
        } catch (const std::exception &e) {
          ++failed;
          std::cerr << e.what() << "\n";
        }
    }
    if (!list)
      std::cout << tests.size() - failed << " passed, " << failed
                << " failed\n";
    return failed != 0;
  }
  return 0;
} catch (const std::exception &e) {
  std::cerr << "bonfort: " << e.what() << "\n";
  return 1;
}
