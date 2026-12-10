// Stage zero only. Production uses frontend.nux.
void lex(const S &s,const S &module={}) {
  int line = 1;
  for (size_t i = 0; i < s.size();) {
    size_t start = i;
    unsigned char c = s[i++];
    if (std::isspace(c)) {
      line += c == '\n';
      continue;
    }
    if (c == '#') {
      while (i < s.size() && s[i] != '\n')
        ++i;
      continue;
    }
    if (std::isalpha(c) || c == '_') {
      while (std::isalnum((unsigned char)s[i]) || s[i] == '_')
        ++i;
    } else if (c == '0' && (s[i] == 'x' || s[i] == 'X')) {
      ++i;
      while (std::isxdigit((unsigned char)s[i]))
        ++i;
    } else if (std::isdigit(c)) {
      auto digits = [&]() {
        while (std::isdigit((unsigned char)s[i]))
          ++i;
      };
      digits();
      if (s[i] == '.' && s[i + 1] != '.') {
        ++i;
        digits();
      }
      if (s[i] == 'e' || s[i] == 'E') {
        ++i;
        if (s[i] == '+' || s[i] == '-')
          ++i;
        digits();
      }
    } else if (c == '"') {
      while (i < s.size() && s[i] != '"' && (unsigned char)s[i] >= 32)
        ++i;
      if (s[i] != '"')
        throw std::runtime_error("unterminated string at line " +
                                 to_string(line));
      ++i;
    } else if ((S("=!<>+-*/%").find(c) != S::npos && s[i] == '=') ||
               (c == '-' && s[i] == '>') || (c == '.' && s[i] == '.') ||
               ((c == '&' || c == '|') && s[i] == c))
      ++i;
    tokens.push_back({s.substr(start, i - start), line});
  }
  tokens.push_back({"", line});
}
static bool widens(S a, S b) {
  if (a == b)
    return true;
  if (fp(a))
    return a == "f32" && b == "f64";
  if (!integer(a))
    return false;
  if (fp(b))
    return bits(a) - sign(a) <= (b == "f32" ? 24 : 53);
  return integer(b) && (!sign(a) || sign(b)) &&
         bits(a) - sign(a) <= bits(b) - sign(b);
}
static int precedence(S s) {
  if (s == "||")
    return 1;
  if (s == "&&")
    return 2;
  if (s == "==" || s == "!=")
    return 3;
  if (s == "<" || s == ">" || s == "<=" || s == ">=")
    return 4;
  if (s == "+" || s == "-")
    return 5;
  if (s == "*" || s == "/" || s == "%")
    return 6;
  return 0;
}
