#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <process.h>
#include <sstream>
#include <string>
#include <windows.h>
#include <winsock2.h>
#include <winsqlite/winsqlite3.h>

namespace fs = std::filesystem;
using P = fs::path;
using S = std::string;
void require(bool ok, const char *msg) {
  if (!ok)
    throw std::runtime_error(msg);
}
std::wstring q(P p) { return L"\"" + p.wstring() + L"\""; }
bool integer(S s, int &result) {
  auto r = std::from_chars(s.data(), s.data() + s.size(), result);
  return r.ec == std::errc{} && r.ptr == s.data() + s.size();
}
struct Scratch {
  P dir = fs::temp_directory_path() /
          ("nux-api-" + std::to_string(GetCurrentProcessId()) + "-" +
           std::to_string(GetTickCount64()));
  Scratch() {
    require(fs::create_directory(dir), "cannot create service directory");
  }
  ~Scratch() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
};
struct Socket {
  SOCKET fd;
  ~Socket() {
    if (fd != INVALID_SOCKET)
      closesocket(fd);
  }
};
struct Database {
  sqlite3 *db = nullptr;
  ~Database() {
    if (db)
      sqlite3_close(db);
  }
  void open(P p) {
    require(sqlite3_open16(p.c_str(), &db) == SQLITE_OK, "cannot open history");
    sqlite3_busy_timeout(db, 500);
    require(
        sqlite3_exec(db,
                     "CREATE TABLE IF NOT EXISTS nux_predictions(id INTEGER "
                     "PRIMARY KEY,x INTEGER NOT NULL,y INTEGER NOT NULL)",
                     nullptr, nullptr, nullptr) == SQLITE_OK,
        "cannot create history");
  }
  auto query(const char *sql) {
    sqlite3_stmt *stmt = nullptr;
    require(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK,
            "query failed");
    return std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>(
        stmt, sqlite3_finalize);
  }
  void insert(int x, int y) {
    if (!db)
      return;
    auto s = query("INSERT INTO nux_predictions(x,y) VALUES(?,?)");
    require(sqlite3_bind_int(s.get(), 1, x) == SQLITE_OK &&
                sqlite3_bind_int(s.get(), 2, y) == SQLITE_OK &&
                sqlite3_step(s.get()) == SQLITE_DONE,
            "history write failed");
  }
  S history() {
    if (!db)
      return "[]";
    auto s = query("SELECT x,y FROM nux_predictions ORDER BY id DESC LIMIT 32");
    S rows;
    int rc;
    while ((rc = sqlite3_step(s.get())) == SQLITE_ROW) {
      if (!rows.empty())
        rows += ",";
      rows += "{\"x\":" + std::to_string(sqlite3_column_int(s.get(), 0)) +
              ",\"y\":" + std::to_string(sqlite3_column_int(s.get(), 1)) + "}";
    }
    require(rc == SQLITE_DONE, "history read failed");
    return "[" + rows + "]";
  }
};
// A failing assertion in exported code must not kill the listener.
int predict(P exe, P dir, int x) {
  auto result = dir / "result";
  fs::remove(result);
  std::wstring cmd =
      q(exe) + L" --worker " + q(dir) + L" " + std::to_wstring(x);
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  require(CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                         CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi),
          "worker launch failed");
  CloseHandle(pi.hThread);
  DWORD rc = 1;
  if (WaitForSingleObject(pi.hProcess, 2000) == WAIT_OBJECT_0)
    GetExitCodeProcess(pi.hProcess, &rc);
  else {
    TerminateProcess(pi.hProcess, 1);
    WaitForSingleObject(pi.hProcess, 1000);
  }
  CloseHandle(pi.hProcess);
  int y;
  require(rc == 0 && bool(std::ifstream(result) >> y), "prediction failed");
  return y;
}
struct Reply {
  S status, body, type = "application/json";
};
Reply request(SOCKET client, S host, P exe, P dir, Database &db) {
  S input;
  char buf[1024];
  auto start = GetTickCount64();
  Reply invalid = {"400 Bad Request", "{\"error\":\"invalid request\"}"};
  while (input.find("\r\n\r\n") == S::npos) {
    int n = recv(client, buf, sizeof(buf), 0);
    if (n <= 0 || input.size() + n > 8192 || GetTickCount64() - start > 2000)
      return invalid;
    input.append(buf, n);
  }
  if (input.find("\r\n\r\n") + 4 != input.size() || input.find('\0') != S::npos)
    return invalid;
  std::istringstream stream(input);
  S line, method, url, version, extra;
  std::getline(stream, line);
  std::istringstream first(line);
  if (!(first >> method >> url >> version) || (first >> extra) ||
      version != "HTTP/1.1")
    return invalid;
  std::map<S, S> headers;
  while (std::getline(stream, line) && line != "\r") {
    auto i = line.find(':');
    if (!i || i == S::npos || line.back() != '\r')
      return invalid;
    S key = line.substr(0, i);
    for (char &c : key) {
      if (c >= 'A' && c <= 'Z')
        c += 32;
      if (!(c >= 'a' && c <= 'z') && c != '-' && !(c >= '0' && c <= '9'))
        return invalid;
    }
    S value = line.substr(i + 1, line.size() - i - 2);
    value.erase(0, value.find_first_not_of(" \t"));
    if (!headers.emplace(key, value).second)
      return invalid;
  }
  if (headers["host"] != host || headers.count("transfer-encoding") ||
      (headers.count("content-length") && headers["content-length"] != "0"))
    return invalid;
  if ((headers.count("origin") && headers["origin"] != "http://" + host) ||
      headers["sec-fetch-site"] == "cross-site")
    return {"403 Forbidden", "{}"};
  if (method == "GET" && url == "/health")
    return {"200 OK", "{\"status\":\"ok\"}"};
  if (method == "GET" && url == "/")
    return {
        "200 OK",
        R"HTML(<!doctype html><meta charset=utf-8><title>Nux local API</title>
<style>body{font:18px system-ui;max-width:36rem;margin:10vh auto;padding:1rem;background:#101827;color:#ecf4ff}button,input{font:inherit;padding:.55rem}button{background:#57e5c4;border:0;cursor:pointer}pre{white-space:pre-wrap}</style>
<h1>Nux local API</h1><label>Integer input <input type=number id=x value=1></label>
<button onclick="callApi(true)">Predict</button> <button onclick="callApi(false)">History</button>
<pre id=output aria-live=polite></pre><script>
async function callApi(p){try{let r=await fetch(p?'/predict?x='+encodeURIComponent(x.value):'/history',
{method:p?'POST':'GET',headers:{'X-Nux-Client':'1'}});output.textContent=r.status+' '+JSON.stringify(await r.json(),null,2)}
catch(e){output.textContent=String(e)}}</script>)HTML",
        "text/html; charset=utf-8"};
  if (headers["x-nux-client"] != "1")
    return {"403 Forbidden", "{}"};
  if (method == "GET" && url == "/history")
    return {"200 OK", db.history()};
  if (method == "POST" && url.starts_with("/predict?x=")) {
    int x;
    if (!integer(url.substr(11), x))
      return invalid;
    int y = predict(exe, dir, x);
    db.insert(x, y);
    return {"200 OK", "{\"y\":" + std::to_string(y) + "}"};
  }
  return {"404 Not Found", "{}"};
}
volatile LONG stopping = 0;
BOOL WINAPI stop(DWORD) {
  InterlockedExchange(&stopping, 1);
  return TRUE;
}
int wmain(int argc, wchar_t **argv) try {
  if (argc == 4 && std::wstring(argv[1]) == L"--worker") {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    P dir = argv[2];
    auto dll = LoadLibraryExW((dir / "handler.dll").c_str(), nullptr,
                              LOAD_LIBRARY_SEARCH_SYSTEM32);
    require(dll, "cannot load handler");
    auto fn = (int (*)(int))GetProcAddress(dll, "nx_predict");
    require(fn, "missing predict");
    int y = fn(std::stoi(argv[3]));
    std::ofstream out(dir / "result");
    out << y;
    out.close();
    return !out;
  }
  require(argc == 3 || argc == 4,
          "usage: nux serve source.nux port [history.db]");
  int port;
  require(integer(P(argv[2]).string(), port) && port >= 1024 && port <= 65535,
          "expected port 1024..65535");
  wchar_t module[32768];
  auto len = GetModuleFileNameW(nullptr, module, 32768);
  require(len && len < 32768, "missing executable");
  P exe = fs::canonical(module),
    compiler = exe.parent_path() / "native/out/nux.exe";
  Scratch temp;
  require(!_wspawnl(_P_WAIT, compiler.c_str(), q(compiler).c_str(),
                    L"service-library", q(fs::absolute(argv[1])).c_str(),
                    q(temp.dir / "handler.dll").c_str(), L"--tiny", nullptr),
          "service build failed");
  WSADATA wsa;
  require(!WSAStartup(MAKEWORD(2, 2), &wsa), "socket initialization failed");
  Socket server{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
  BOOL exclusive = TRUE;
  require(!setsockopt(server.fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                      (char *)&exclusive, sizeof(exclusive)),
          "socket unavailable");
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons((u_short)port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  require(!bind(server.fd, (sockaddr *)&addr, sizeof(addr)) &&
              !listen(server.fd, 16),
          "port unavailable");
  Database db;
  if (argc == 4)
    db.open(argv[3]);
  S host = "127.0.0.1:" + std::to_string(port);
  SetConsoleCtrlHandler(stop, TRUE);
  std::cout << "http://" << host << "/\n" << std::flush;
  while (!stopping) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(server.fd, &set);
    timeval wait{0, 250000};
    int ready = select(0, &set, nullptr, nullptr, &wait);
    require(ready >= 0, "listener failed");
    if (!ready)
      continue;
    Socket c{accept(server.fd, nullptr, nullptr)};
    if (c.fd == INVALID_SOCKET)
      continue;
    DWORD ms = 1500;
    if (setsockopt(c.fd, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms)) ||
        setsockopt(c.fd, SOL_SOCKET, SO_SNDTIMEO, (char *)&ms, sizeof(ms)))
      continue;
    Reply reply;
    try {
      reply = request(c.fd, host, exe, temp.dir, db);
    } catch (const std::exception &e) {
      std::cerr << e.what() << "\n";
      reply = {"500 Internal Server Error", "{\"error\":\"service failed\"}"};
    }
    S response =
        "HTTP/1.1 " + reply.status +
        "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Frame-Options: "
        "DENY\r\nX-Content-Type-Options: nosniff\r\nContent-Type: " +
        reply.type +
        "\r\nContent-Length: " + std::to_string(reply.body.size()) +
        "\r\n\r\n" + reply.body;
    for (size_t pos = 0; pos < response.size();) {
      int n = send(c.fd, response.data() + pos, int(response.size() - pos), 0);
      if (n <= 0)
        break;
      pos += n;
    }
  }
  return 0;
} catch (const std::exception &e) {
  std::cerr << "nux service: " << e.what() << "\n";
  return 1;
}
