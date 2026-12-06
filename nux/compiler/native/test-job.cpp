#include <windows.h>
#include <filesystem>
#include <iostream>
#include <set>
namespace fs=std::filesystem;
#include "limits.hpp"
int wmain(int argc,wchar_t** argv){
    if(argc==1){
        STARTUPINFOW si{}; si.cb=sizeof si;
        PROCESS_INFORMATION pi{};
        wchar_t cmd[]=L"child leaf";
        if(!CreateProcessW(argv[0],cmd,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return 7;
        WaitForSingleObject(pi.hProcess,INFINITE);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        return 0;
    }
    if(std::wstring(argv[1])==L"leaf")return 0;
    RunLimits limits;
    auto exe=fs::absolute(argv[0]);
    if(limits.execute(exe)!=7)return 1;
    limits.processes=2;
    return limits.execute(exe);
}
