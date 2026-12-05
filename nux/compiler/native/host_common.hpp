#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <json.hpp>
#include <map>
#include <memory>
#include <process.h>
#include <regex>
#include <set>
#include <vector>

namespace fs = std::filesystem;
using S = std::string;
using J = nlohmann::json;
using P = fs::path;
void require(bool b, S why) {
  if (!b)
    throw std::runtime_error(why);
}
S utf(P p) {
  auto s = p.u8string();
  return S(s.begin(), s.end());
}
P path(S s) { return fs::u8path(s); }
S read(P p, size_t limit = 16 << 20) {
  std::ifstream f(p, std::ios::binary | std::ios::ate);
  require(bool(f), "cannot open " + utf(p));
  auto n = f.tellg();
  require(n >= 0 && size_t(n) <= limit, "file too large");
  S s(size_t(n), '\0');
  f.seekg(0);
  f.read(s.data(), n);
  require(bool(f), "read failed");
  return s;
}
S hash(const S &s) {
  BCRYPT_ALG_HANDLE alg;
  require(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                      0) == 0,
          "SHA256 unavailable");
  S digest(32, 0);
  auto rc = BCryptHash(alg, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(),
                       (PUCHAR)digest.data(), 32);
  BCryptCloseAlgorithmProvider(alg, 0);
  require(rc == 0, "hash failed");
  return digest;
}
S hex(const S &s) {
  const char *digits = "0123456789abcdef";
  S out;
  for (unsigned char b : s) {
    out += digits[b >> 4];
    out += digits[b & 15];
  }
  return out;
}
S ident(S s) {
  require(
      std::regex_match(s, std::regex("[a-z][a-z0-9_]{0,63}")) &&
          !std::regex_match(s, std::regex("con|prn|aux|nul|com[0-9]|lpt[0-9]")),
      "invalid name " + s);
  return s;
}
void metadata(const J &m) {
  ident(m.at("name"));
  S version = m.at("version");
  require(version.size() <= 64 &&
              std::regex_match(version, std::regex("[0-9]+\\.[0-9]+\\.[0-9]+")),
          "invalid version");
  require(m.size() == 5 &&
              (m.at("mode") == "window" || m.at("mode") == "console"),
          "invalid app mode");
  for (auto k : {"width", "height"})
    require(m.at(k).is_number_integer() && m[k] >= 1 && m[k] <= 2048,
            "invalid dimensions");
}
const S magic = "NUXE\x01\r\n\x1a";
struct Bundle {
  J meta;
  S wasm;
};
Bundle unpack(const S &s) {
  require(s.size() >= 52 && s.size() <= 16 * 1024 * 1024 &&
              s.starts_with(magic),
          "invalid Nuxe bundle");
  require(hash(s.substr(40)) == s.substr(8, 32), "checksum mismatch");
  uint32_t n;
  memcpy(&n, s.data() + 40, 4);
  require(n <= 4096 && 52 + n <= s.size(), "invalid header");
  Bundle b{J::parse(s.substr(44, n)), s.substr(44 + n)};
  metadata(b.meta);
  require(b.wasm.starts_with(S("\0asm\1\0\0\0", 8)), "invalid payload");
  return b;
}
S pack(J m, S wasm) {
  S h = m.dump();
  uint32_t n = (uint32_t)h.size();
  S body = S((char *)&n, 4) + h + wasm;
  S blob = magic + hash(body) + body;
  unpack(blob);
  return blob;
}
