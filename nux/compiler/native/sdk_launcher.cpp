#include <filesystem>
#include <iostream>
#include <process.h>
#include <string>
#include <vector>
#include <windows.h>
#include <shellapi.h>
#include <fstream>
#include <algorithm>
#pragma comment(lib,"shell32.lib")
namespace fs = std::filesystem;
using S = std::wstring;

// _wspawnv joins its arguments. Escape each one using Windows CRT rules.
S quote(const S &s) {
  S out = L"\"";
  size_t slashes = 0;
  for (auto c : s) {
    if (c == L'\\') {
      ++slashes;
      continue;
    }
    out.append(c == L'"' ? 2 * slashes + 1 : slashes, L'\\');
    slashes = 0;
    out += c;
  }
  return out + S(2 * slashes, L'\\') + L"\"";
}

#include "terminal.hpp"
int wmain(int argc, wchar_t **argv) try {
  wchar_t buf[32768];
  auto size = GetModuleFileNameW(nullptr, buf, 32768);
  if (!size || size == 32768)
    return 1;
  fs::path module(buf), root = fs::canonical(module.parent_path());
  S tool = module.stem().wstring(), cmd = argc > 1 ? argv[1] : L"help";
  // Only explicit CLI selection can launch a sibling SDK.
  if (cmd.starts_with(L"+")) {
    S id = cmd.substr(1);
    if (!id.starts_with(L"preview-") || id.size() < 9 || id.size() > 12 ||
        id[8] == '0' || id.find_first_not_of(L"0123456789", 8) != S::npos ||
        argc < 3 || argv[2][0] == L'+')
      throw std::runtime_error("expected nux +preview-N <command>");
    fs::path sibling = id == L"preview-26" ? root : root.parent_path() / id;
    fs::path exe = sibling / L"nux.exe";
    if (!fs::is_regular_file(exe) || fs::canonical(exe) != exe ||
        !fs::is_regular_file(sibling / L"native/out/nux.exe"))
      throw std::runtime_error(
          "requested SDK is missing or redirected; no fallback");
    for (auto var : {L"NUX_COMPILER", L"NUX_LLVM_BIN", L"BONFORT_MODULES"})
      _wputenv_s(var, L"");
    std::vector<S> args{quote(exe.wstring())};
    for (int i = 2; i < argc; ++i)
      args.push_back(quote(argv[i]));
    std::vector<const wchar_t *> raw;
    for (auto &arg : args)
      raw.push_back(arg.c_str());
    raw.push_back(nullptr);
    auto rc = _wspawnv(_P_WAIT, exe.c_str(), raw.data());
    if (rc == -1)
      throw std::runtime_error("cannot start requested SDK");
    return static_cast<int>(rc);
  }
  if(cmd==L"opencv" || cmd==L"camera"){
    if(argc!=5 && !(cmd==L"camera" && argc==6 && S(argv[3])==L"--video"))throw std::runtime_error("usage: nux camera pipeline.nux INDEX new.png or nux camera pipeline.nux --video file new.png or nux opencv pipeline.nux input.png new-output.png");
    auto overridePath=_wgetenv(L"NUX_OPENCV_PYTHON");
    auto localApp=_wgetenv(L"LOCALAPPDATA");
    fs::path python=overridePath?fs::path(overridePath):
        (localApp?fs::path(localApp):fs::path{})/"Nux/addons/opencv/Scripts/python.exe";
    if(!python.is_absolute()||!fs::is_regular_file(python))
      throw std::runtime_error("OpenCV host missing. Open nux docs and search for OpenCV setup.");
    auto host=root/"native/vision_host.py";
    if(!fs::is_regular_file(host))throw std::runtime_error("OpenCV adapter missing from SDK");
    auto rc=_wspawnl(_P_WAIT,python.c_str(),quote(python.wstring()).c_str(),L"-I",
      quote(host.wstring()).c_str(),quote((root/"nux.exe").wstring()).c_str(),
      quote(argv[2]).c_str(),quote(argv[argc-2]).c_str(),quote(argv[argc-1]).c_str(),cmd==L"opencv"?L"image":argc==6?L"video":L"camera",nullptr);
    if(rc==-1)throw std::runtime_error("cannot start OpenCV host");
    return static_cast<int>(rc);
  }

  if(cmd==L"docs"){
    auto page=root/"docs/index.html";
    if(!fs::is_regular_file(page))throw std::runtime_error("documentation missing from SDK");
    if(argc==3 && S(argv[2])==L"--path"){std::wcout<<page.wstring()<<L"\n";return 0;}
    if(argc!=2)throw std::runtime_error("expected nux docs [--path]");
    if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",page.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
      throw std::runtime_error("cannot open browser. Run nux docs --path");
    return 0;
  }
  if(cmd==L"search"){
    if(argc!=3||!*argv[2])throw std::runtime_error("expected nux search term");
    std::ifstream catalog(root/"docs/catalog.tsv");
    if(!catalog)throw std::runtime_error("library index missing from SDK");
    auto fold=[](std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;};
    auto query=fold(fs::path(argv[2]).string());
    bool found=false;
    std::string line;
    while(std::getline(catalog,line))
      if(fold(line).find(query)!=std::string::npos){
        found=true;std::cout<<line.substr(0,line.rfind('\t'))<<"\n";
      }
    if(!found){std::cerr<<"No matching library\n";return 1;}
    return 0;
  }
  int first = 1;
  if (_wcsicmp(tool.c_str(), L"nux") == 0) {
    tool = L"native";
    if (cmd == L"data") { tool=L"nux-data"; first=2; }
    else if (cmd == L"pack" || cmd == L"builder") {
      tool = cmd == L"builder" && argc == 4 ? L"bonfort" : L"nux-builder";
    } else if (cmd == L"serve") {
      tool = L"nux-service";
      first = 2;
    } else if (cmd == L"sdk" || cmd == L"bonfort" || cmd == L"nuxe") {
      tool = cmd;
      first = 2;
    } else if (cmd == L"doctor" || cmd == L"fmt" || cmd == L"fix" ||
               cmd == L"test" || cmd == L"new" || cmd == L"tree" ||
               cmd == L"env" || cmd == L"history" || cmd == L"pkg" || cmd == L"add" || cmd == L"remove" ||
               cmd == L"lock" || cmd == L"list" ||
               ((cmd == L"build" || cmd == L"run" || cmd == L"check" ||
                 cmd == L"inspect") &&
                (argc == 2 || S(argv[2]).starts_with(L"--"))) ||
               (cmd == L"inspect" && argc >= 3 &&
                fs::path(argv[2]).extension() == L".nuxe")) {
      tool = L"bonfort";
    } else if (cmd == L"run" && argc >= 3 &&
               fs::path(argv[2]).extension() == L".nuxe") {
      tool = L"nuxe";
      first = 2;
    } else if (cmd == L"deploy" || cmd == L"edit" || cmd == L"update" ||
               cmd == L"uninstall" ||
               (cmd == L"run" && argc >= 3 &&
                (fs::path(argv[2]).extension() == L".nuxi" ||
                 (argc >= 4 && S(argv[3]) == L"bin"))) ||
               (cmd == L"build" && argc >= 4 &&
                fs::path(argv[3]).extension() == L".nuxi")) {
      tool = L"sdk";
    } else if (cmd == L"build-native") {
      for (int i = 3; i < argc; ++i)
        if (S(argv[i]) == L"--profile")
          tool = L"sdk";
    } else if (cmd == L"help" || cmd == L"--help") {
      guide(); return 0;
    }
  }
  if(cmd==L"run" && tool!=L"native"){
    for(int i=2;i<argc;++i){
      S flag=argv[i];
      if(flag==L"--limited"||flag==L"--memory-mib"||flag==L"--timeout-ms"||flag==L"--processes")
        throw std::runtime_error("limits require a native source file: nux run file.nux --limited");
    }
  }
  fs::path exe;
  std::vector<S> args;
  if (tool == L"native")
    exe = root / "native/out/nux.exe";
  else if (tool == L"sdk")
    exe = root.parent_path() / "1.0.0/nux.exe";
  else {
    exe = root / (tool + L".exe");
  }
  if (!_wgetenv(L"NUX_LLVM_BIN") && fs::is_directory(root / "llvm"))
    _wputenv_s(L"NUX_LLVM_BIN", (root / "llvm").c_str());
  if (tool == L"sdk" && !fs::exists(exe)) {
    std::cerr << "Original SDK not present in this portable installation.\n";
    return 1;
  }
  args.insert(args.begin(), quote(exe.wstring()));
  for (int i = first; i < argc; ++i)
    args.push_back(quote(argv[i]));
  std::vector<const wchar_t *> raw;
  for (auto &arg : args)
    raw.push_back(arg.c_str());
  raw.push_back(nullptr);
  bool ui=decorated() && (cmd==L"run"||cmd==L"build"||cmd==L"check"||
      cmd==L"test"||cmd==L"device"||cmd==L"object"||cmd==L"firmware"||cmd==L"doctor");
  if(cmd==L"play")welcome("play");
  if(ui)commandStart(cmd,cmd==L"run" && tool==L"native");
  const auto started=GetTickCount64();
  auto rc = _wspawnv(_P_WAIT, exe.c_str(), raw.data());
  if (rc == -1) {
    std::wcerr << L"Cannot launch " << exe << L"\n";
    return 1;
  }
  if(ui)commandEnd(cmd,rc,GetTickCount64()-started);
  return static_cast<int>(rc);
} catch (const std::exception &e) {
  std::cerr << e.what() << "\n";
  return 1;
}
