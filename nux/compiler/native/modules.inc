// Inside Lower. Load each module once, then bind names in its own scope.
using Symbols = std::map<S, S>;
std::map<S, Symbols> scopes;
std::set<S> loading;
size_t totalTokens = 0;
S moduleSource(const S &n) {
  need(n.size() <= 64 &&
           n.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") ==
               S::npos,
       "invalid library name " + n);
  fs::path file;
  if (auto env = _wgetenv(L"BONFORT_MODULES")) {
    need(fs::path(env).is_absolute(), "expected absolute Bonfort environment");
    file = fs::path(env) / (n + ".nux");
  } else {
    wchar_t exe[32768];
    auto length = GetModuleFileNameW(nullptr, exe, 32768);
    need(length && length < 32768, "cannot locate SDK");
    auto root = fs::path(exe).parent_path().parent_path();
    file = root / "stdlib" / (n + ".nux");
    if (!fs::exists(file))
      file = root.parent_path() / "bonfort/framework" / (n + ".nux");
  }
  need(fs::is_regular_file(file) && !fs::is_symlink(file) &&
           fs::file_size(file) <= 4 * 1024 * 1024,
       "missing or invalid library " + n +
           "; check nux list and project dependencies");
  std::ifstream stream(file, std::ios::binary);
  need(bool(stream), "cannot read library " + n);
  S source((std::istreambuf_iterator<char>(stream)), {});
  if (source.starts_with("\xef\xbb\xbf"))
    source.erase(0, 3);
  return source;
}
void expand(S mod, std::vector<Token> input, std::vector<Token> &result) {
  need(loading.size() < 32 && loading.insert(mod).second,
       "cyclic or deeply nested import " + mod);
  need(input.front().text != "readable",
       "readable requires nux +preview-13. Use func main(){...} for classic "
       "syntax");
  totalTokens += input.size();
  need(totalTokens <= 500000, "too many tokens");
  auto &scope = scopes[mod];
  Symbols qualifiers;
  std::vector<Token> body;
  int depth = 0;
  auto add = [&](S name, S symbol) {
    need(!scope.count(name) || scope.at(name) == symbol,
         "conflicting name " + name + "; use a library alias");
    scope[name] = symbol;
  };
  auto identifier = [&](S s) {
    need(!s.empty() && (s[0] == '_' || std::isalpha((unsigned char)s[0])),
         "expected identifier");
    return s;
  };
  for (size_t i = 0; i + 1 < input.size(); ++i) {
    auto tok = input[i];
    tokens[0] = tok;
    bool standard = tok.text == "from" && input[i + 1].text == ".";
    if (!depth && (tok.text == "use" || standard)) {
      auto take = [&](const S &expected) {
        need(input.at(++i).text == expected,
             "expected " + expected + " in import");
      };
      if (standard) {
        take(".");
        take("std");
        take(":");
        take(":");
        take("use");
      }
      bool compact = standard || input.at(i + 1).text == "<";
      auto importName = [&]() {
        if (compact)
          take("<");
        auto name = identifier(input.at(++i).text);
        if (compact)
          take(">");
        return name;
      };
      S n = importName();
      bool alias = input.at(i + 1).text == "as";
      S key = n;
      if (alias) {
        ++i;
        key = importName();
      }
      need(input.at(++i).text == ";", "expected ; after import");
      need(!loading.count(n), "cyclic import " + n);
      need(!qualifiers.count(key) || qualifiers.at(key) == n,
           "conflicting module alias " + key);
      qualifiers[key] = n;
      if (modules.insert(n).second) {
        auto lib = std::make_unique<Lower>();
        lib->lex(moduleSource(n),n);
#ifdef NUX_BOOTSTRAP_FRONTEND
        for (auto &t : lib->tokens) t.module = n;
#endif
        expand(n, std::move(lib->tokens), result);
        tokens[0] = tok;
      }
      if (!alias)
        for (auto &[name, symbol] : scopes.at(n))
          add(name, symbol);
      continue;
    }
    if (!depth &&
        (tok.text == "func" || tok.text == "struct" || tok.text == "type")) {
      auto &decl = input.at(i + 1);
      S name = identifier(decl.text);
      need(mod.empty() || name != "main", "imported module cannot define main");
      decl.text = mod.empty() ? name : mod + "." + name;
      add(name, decl.text);
    }
    need(mod.empty() || depth || tok.text != "export",
         "imported module cannot export ABI functions");
    depth += (tok.text == "{") - (tok.text == "}");
    need(depth >= 0 && depth <= 128, "invalid nesting");
    body.push_back(tok);
  }
  need(depth == 0, "unclosed block");
  for (size_t i = 0; i < body.size(); ++i) {
    auto tok = body[i];
    tokens[0] = tok;
    if (i + 2 < body.size() && body[i + 1].text == ":" &&
        body[i + 2].text == ":") {
      need(i + 3 < body.size() && qualifiers.count(tok.text),
           "unknown module alias " + tok.text);
      auto &names = scopes.at(qualifiers.at(tok.text));
      i += 3;
      need(names.count(body[i].text),
           "unknown member " + tok.text + "::" + body[i].text);
      tok.text = names.at(body[i].text);
    } else if (i + 1 < body.size() && body[i + 1].text == "(" &&
               scope.count(tok.text)) {
      tok.text = scope.at(tok.text);
    }
    result.push_back(std::move(tok));
  }
  loading.erase(mod);
}
void resolveModules() {
  auto source = std::move(tokens);
  Token end = source.back();
  tokens = {end};
  std::vector<Token> program;
  expand("", std::move(source), program);
  program.push_back(end);
  tokens = std::move(program);
}
S typeName() {
  auto &names = scopes.at(tokens.at(pos).module);
  S key = name();
  return type(names.count(key) ? names.at(key) : key);
}
