// Windows host services. Included after the Nux translator.
#include <filesystem>
#include <fstream>
#include <process.h>
#include <windows.h>
namespace fs = std::filesystem;

struct Scratch {
    fs::path dir = fs::temp_directory_path() / ("nux-" + std::to_string(GetCurrentProcessId()));
    explicit Scratch(const char* suffix = "") { dir += suffix; if (!fs::create_directory(dir)) throw std::runtime_error("temporary directory exists"); }
    ~Scratch() { std::error_code ec; fs::remove_all(dir, ec); }
};

static std::wstring quoted(const fs::path& path) {
    return L"\"" + path.wstring() + L"\"";
}

#include "native_cli.hpp"
#include "play.hpp"
#include "devices.hpp"
#include "verify_frontend.hpp"
int wmain(int argc, wchar_t** argv) try {
    std::wstring cmd = argc > 1 ? argv[1] : L"help";
    if(cmd==L"device")return deviceCLI(argc,argv);
    if(cmd==L"play" && argc==2)return play();
    if (cmd == L"version") { std::cout << "Nux native preview 26\n"; return 0; }
    if(cmd==L"verify-frontend" && argc==2)return verifyFrontend();
    if(cmd==L"rebuild-frontend"){
        if(argc!=3)throw std::runtime_error("usage: rebuild-frontend <new.dll>");
        wchar_t buf[32768];
        auto len=GetModuleFileNameW(nullptr,buf,32768);
        if(!len||len==32768)throw std::runtime_error("cannot locate compiler");
        auto src=(fs::path(buf).parent_path().parent_path()/"frontend.nux").wstring();
        if(fs::exists(argv[2]))throw std::runtime_error("choose a new output path");
        wchar_t lib[]=L"library",tiny[]=L"--tiny";
        wchar_t* args[]={argv[0],lib,src.data(),argv[2],tiny,nullptr};
        return nativeBuild(5,args);
    }
    if(cmd==L"boards"){
      for(auto& b:boards)std::cout<<b.name<<" "<<b.target<<" flash="<<b.flash<<" ram="<<b.ram<<"\n";
      return 0;
    }
    if(cmd==L"builder-library"||cmd==L"firmware"||cmd==L"service-library")return nativeBuild(argc,argv);
    if (cmd == L"targets") {
        for (auto& t : targets) std::cout << t.name << (std::string(t.name)=="macos-x64"?"  macho/o (tiny)":std::string(t.name)=="linux-i386"?"  elf/o (tiny)":t.machine ? "  exe/obj" : "  object only") << "\n";
        return 0;
    }
    if (cmd == L"build" || cmd == L"build-native" || cmd == L"run" || cmd == L"library" || cmd == L"object" || cmd==L"check" || cmd==L"inspect")
        return nativeBuild(argc,argv);
    if (cmd == L"legacy-run") cmd=L"run";
    if (cmd == L"legacy-build") cmd=L"build";
    bool self = cmd == L"self-build";
    bool run = cmd == L"run";
    bool emit = cmd == L"emit-compiler";
    if (!((self || emit || run) && argc == 3) &&
        !((cmd == L"build" || cmd == L"build-native") && (argc == 3 || argc == 4))) {
        std::cout << "Nux native preview\n  build | build-native <source.nux> [output.exe] [--target NAME] [--tiny]\n  object <source.nux> [output] [--target NAME] [--tiny]\n  check | inspect <source.nux> [--target NAME] [--tiny]\n  library <source.nux> [output.dll] [--target NAME] [--tiny]\n  rebuild-frontend <output.dll>\n  verify-frontend\n  boards | firmware <source.nux> <out.bin|out.elf> --board NAME\n  targets\n  legacy-run | legacy-build <source.nux>\n"
                     "  run <source.nux> [--tiny]\n  self-build <compiler.exe>\n"
                     "  emit-compiler <output.cpp>\n  version\n";
        return cmd == L"help" || cmd == L"--help" ? 0 : 1;
    }

    wchar_t module[32768];
    auto size = GetModuleFileNameW(nullptr, module, 32768);
    if (!size || size == 32768) throw std::runtime_error("cannot locate compiler");
    auto root = fs::path(module).parent_path().parent_path();
    Scratch temp;
    auto input = self || emit ? root / "compiler.nux" : fs::absolute(argv[2]);
    if (input.extension() != ".nux") throw std::runtime_error("expected .nux source");
    auto cpp = temp.dir / "program.cpp";
    auto exe = temp.dir / "program.exe";
    std::ifstream in(input, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open input");
    std::ofstream out(cpp, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    source = &in;
    destination = &out;
    if (self || emit) out << "#define NUX_COMPILER\n";
    out << "#include \"runtime.hpp\"\n#line 1 \"source.nux\"\n";
    if (failed(nx_translate())) {
        std::cerr << input << ":" << line << ": unsupported token or malformed string\n";
        return 1;
    }
    out << (self || emit ? "\n#include \"driver.hpp\"\n" : "\nint main() try { nx_main(); } catch(const std::exception& e){ std::cerr << e.what() << std::endl; return 1; }\n");
    out.close();
    if (emit) { fs::copy_file(cpp, argv[2]); return 0; }

    auto obj = temp.dir / "program.obj";
    auto status = _wspawnlp(_P_WAIT, L"cl.exe", L"cl.exe", L"/nologo", L"/std:c++20",
        L"/EHsc", L"/O2", L"/MT", L"/utf-8", L"/we4715", L"/I", quoted(root).c_str(),
        quoted(cpp).c_str(), (L"/Fo" + quoted(obj)).c_str(),
        (L"/Fe" + quoted(exe)).c_str(), nullptr);
    if (status == -1) throw std::runtime_error("cl.exe unavailable. Use the x64 Native Tools prompt.");
    if (status) return 1;
    if (run) return static_cast<int>(_wspawnl(_P_WAIT, exe.c_str(), quoted(exe).c_str(), nullptr));
    auto output = self ? fs::path(argv[2]) : argc == 4 ? fs::path(argv[3]) : input.replace_extension(".exe");
    if (output.extension() != ".exe") throw std::runtime_error("expected .exe output");
    fs::copy_file(exe, output, fs::copy_options::overwrite_existing);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "nux: " << e.what() << "\n";
    return 1;
}
