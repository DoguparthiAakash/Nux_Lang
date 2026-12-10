#define NOMINMAX
#include <windows.h>
#include <process.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
using W=std::wstring;
static const size_t limit=32u*1024*1024;
struct Handle {
    HANDLE h=nullptr;
    ~Handle(){if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    void close(){if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
};
static W wide(const char* s,int n){
    if(!n)return {};
    int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,n,nullptr,0);
    if(!len)throw std::runtime_error("invalid UTF-8 argument");
    W w(len,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,n,w.data(),len);
    if(w.find(L'\0')!=W::npos)throw std::runtime_error("embedded NUL in argument");
    return w;
}
static W quote(const W& s){
    W result=L"\"";size_t back=0;
    for(auto c:s){if(c==L'\\'){++back;continue;}
        result.append(c==L'"'?2*back+1:back,L'\\');back=0;result+=c;}
    return result+W(2*back,L'\\')+L"\"";
}
static void receive(HANDLE h,std::string& result){
    char buf[8192];DWORD n;
    for(;;){
        if(!ReadFile(h,buf,sizeof buf,&n,nullptr)){
            if(GetLastError()==ERROR_BROKEN_PIPE)return;
            throw std::runtime_error("cannot read data");
        }
        if(!n)return;
        if(result.size()+n>limit)throw std::runtime_error("data result exceeds 32 MiB");
        result.append(buf,n);
    }
}
static int invoke(const W& operation,const W& file,const W& arg,bool two,std::string& result){
    HMODULE module;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&invoke),&module))throw std::runtime_error("cannot locate data runtime");
    wchar_t path[32768];DWORD size=GetModuleFileNameW(module,path,32768);
    if(!size || size>=32768)throw std::runtime_error("cannot locate data host");
    const auto dir=fs::path(path).parent_path();
    auto exe=dir/L"nux-data.exe";
    if(!fs::is_regular_file(exe))exe=dir.parent_path().parent_path()/L"nux-data.exe";
    W command=quote(exe.wstring())+L" "+operation+L" "+quote(file);
    if(two)command+=L" "+quote(arg);
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handle rd,wr,nul;
    if(!CreatePipe(&rd.h,&wr.h,&sa,0) || !SetHandleInformation(rd.h,HANDLE_FLAG_INHERIT,0))
        throw std::runtime_error("cannot open data pipe");
    nul.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    if(nul.h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot open child input");
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=nul.h;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=wr.h;
    SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    std::vector<char> storage(bytes);
    si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes))throw std::runtime_error("cannot prepare child");
    struct Attributes{LPPROC_THREAD_ATTRIBUTE_LIST p;~Attributes(){DeleteProcThreadAttributeList(p);}} attrs{si.lpAttributeList};
    HANDLE inherited[]={wr.h,nul.h};
    if(!UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),nullptr,nullptr))
        throw std::runtime_error("cannot select child handles");
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,
        nullptr,nullptr,&si.StartupInfo,&pi))throw std::runtime_error("cannot start Nux data adapter");
    Handle proc{pi.hProcess},thread{pi.hThread};wr.close();
    try{ receive(rd.h,result); }catch(...){TerminateProcess(proc.h,1);WaitForSingleObject(proc.h,INFINITE);throw;}
    DWORD rc;
    if(WaitForSingleObject(proc.h,INFINITE)!=WAIT_OBJECT_0 || !GetExitCodeProcess(proc.h,&rc))
        throw std::runtime_error("cannot wait for data adapter");
    return rc?1:0;
}
struct Text {char* data;int len,capacity;};
extern "C" __declspec(dllexport) int nx_data(int op,const char* a,int n,const char* b,int m,Text* out) noexcept {
    std::string result;int status=0;
    try{
        W path=wide(a,n);
        if(op==0){
            Handle f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
            if(f.h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot open text file");
            receive(f.h,result);
            if(result.starts_with("\xef\xbb\xbf"))result.erase(0,3);
            if(!result.empty() && !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,result.data(),int(result.size()),nullptr,0))
                throw std::runtime_error("file is not UTF-8 text");
        }else if(op==1){
            if(m<0 || size_t(m)>limit)throw std::runtime_error("text exceeds 32 MiB");
            Handle f{CreateFileW(path.c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
            if(f.h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot create new text file");
            DWORD written=0;
            if(!WriteFile(f.h,b,m,&written,nullptr) || written!=DWORD(m)){
                FILE_DISPOSITION_INFO remove{TRUE};SetFileInformationByHandle(f.h,FileDispositionInfo,&remove,sizeof remove);
                throw std::runtime_error("cannot write text file");
            }
        }else{
            const wchar_t* ops[]={L"read",L"read",L"tensor",L"sort",L"fetch",L"--column-i32",L"--files",L"--file-info",L"--columns",L"--profile",L"--page",L"--export-rows",L"--bar-image"};
            if(op<2 || op>14)throw std::runtime_error("unknown data operation");
            status=invoke(ops[op-2],path,wide(b,m),op!=2,result);
        }
    }catch(const std::exception& e){result=e.what();status=1;}
    out->len=int(result.size());out->capacity=out->len+1;
    out->data=static_cast<char*>(HeapAlloc(GetProcessHeap(),0,out->capacity));
    if(!out->data){out->len=out->capacity=0;return 2;}
    memcpy(out->data,result.c_str(),out->capacity);
    return status;
}
