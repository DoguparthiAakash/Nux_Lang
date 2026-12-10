#include <charconv>

// A bounded ASCII line protocol shared by live ports and recorded data.
struct SampleStream {
    std::string line;
    bool oversized=false;
    uint64_t received=0,rejected=0;
    template<class Sink> void finish(Sink& sink){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        int32_t sample=0;
        auto result=std::from_chars(line.data(),line.data()+line.size(),sample);
        if(oversized || line.empty() || result.ec!=std::errc{} || result.ptr!=line.data()+line.size()){
            ++rejected;
        }else{
            sink(sample);
            ++received;
        }
        line.clear();
        oversized=false;
    }
    template<class Sink> void feed(char byte,Sink& sink){
        if(byte=='\n')finish(sink);
        else if(line.size()<48)line+=byte;
        else oversized=true;
    }
};
template<class Sink>
static void readRecording(const std::wstring& source,SampleStream& stream,Sink& sink,unsigned count=0){
    std::ifstream input(fs::path(source),std::ios::binary);
    if(!input)throw std::runtime_error("cannot open recording");
    char byte;
    while((!count||stream.received<count)&&input.get(byte))stream.feed(byte,sink);
    if(input.bad())throw std::runtime_error("recording read failed");
    if(input.eof()&&(!stream.line.empty()||stream.oversized))stream.finish(sink);
}

static int recordingStats(const std::wstring& path){
    SampleStream stream;
    int32_t low=0,high=0;
    auto observe=[&](int32_t value){
        if(!stream.received || value<low)low=value;
        if(!stream.received || value>high)high=value;
    };
    readRecording(path,stream,observe);
    std::cout<<"samples="<<stream.received<<"\ninvalid="<<stream.rejected<<"\n";
    if(stream.received)std::cout<<"min="<<low<<"\nmax="<<high<<"\n";
    return stream.received && !stream.rejected ? 0 : 1;
}
static bool comName(const std::wstring &name){
    return name.size()>=4 && name.size()<=7 && name.starts_with(L"COM") && name[3]!=L'0'
        && name.find_first_not_of(L"0123456789",3)==std::wstring::npos;
}
static int deviceCLI(int argc,wchar_t **argv){
    using W=std::wstring;
    if(argc==4 && W(argv[2])==L"stats")return recordingStats(argv[3]);
    if(argc==3 && W(argv[2])==L"list"){
        std::vector<wchar_t> names(65536);
        if(!QueryDosDeviceW(nullptr,names.data(),DWORD(names.size())))throw std::runtime_error("cannot enumerate DOS devices");
        unsigned found=0;
        for(auto p=names.data();*p;p+=wcslen(p)+1)
            if(comName(p)){std::wcout<<p<<L"\n";++found;}
        if(!found)std::cout<<"No COM ports found\n";
        return 0;
    }
    if(argc<5 || argc%2==0)throw std::runtime_error("use device handler.nux --port COM3 or --replay samples.txt");
    W mode=argv[3],source=argv[4];
    const bool live=mode==L"--port";
    if(!(live?comName(source):mode==L"--replay"))throw std::runtime_error("invalid device input");
    unsigned baud=115200,count=live?16:0,timeout=10000;
    std::set<W> seen;
    for(int i=5;i<argc;i+=2){
        W key=argv[i],value=argv[i+1];
        if(!seen.insert(key).second||value.empty()||value.size()>8||value.find_first_not_of(L"0123456789")!=W::npos)
            throw std::runtime_error("invalid device option");
        auto n=std::stoul(value);
        if(key==L"--baud"&&live&&n>=300&&n<=4000000)baud=n;
        else if(key==L"--count"&&n>=1&&n<=1000000)count=n;
        else if(key==L"--timeout-ms"&&live&&n>=1&&n<=3600000)timeout=n;
        else throw std::runtime_error("invalid device option or range");
    }
    Scratch work("-device");
    auto library=(work.dir/"classifier.dll").wstring();
    wchar_t command[]=L"service-library";
    wchar_t* args[]={argv[0],command,argv[2],library.data(),nullptr};
    if(nativeBuild(4,args))return 1;
    struct Loaded{HMODULE dll;~Loaded(){if(dll)FreeLibrary(dll);}};
    Loaded model{LoadLibraryExW(library.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32)};
    if(!model.dll)throw std::runtime_error("cannot load compiled classifier");
    auto predict=reinterpret_cast<int32_t(*)(int32_t)>(GetProcAddress(model.dll,"nx_predict"));
    if(!predict)throw std::runtime_error("expected exported predict(i32) -> i32");
    SampleStream stream;
    auto sink=[&](int32_t value){std::cout<<value<<','<<predict(value)<<'\n'<<std::flush;};
    if(live){
        struct Port{HANDLE h;~Port(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
        Port port{CreateFileW((L"\\\\.\\"+source).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr)};
        if(port.h==INVALID_HANDLE_VALUE)throw std::runtime_error("cannot open COM port; check name and close other monitors");
        DCB cfg{};cfg.DCBlength=sizeof cfg;
        if(!GetCommState(port.h,&cfg))throw std::runtime_error("cannot read serial settings");
        cfg.BaudRate=baud;cfg.ByteSize=8;cfg.Parity=NOPARITY;cfg.StopBits=ONESTOPBIT;
        cfg.fBinary=TRUE;cfg.fParity=FALSE;cfg.fOutxCtsFlow=FALSE;cfg.fOutxDsrFlow=FALSE;
        cfg.fOutX=FALSE;cfg.fInX=FALSE;cfg.fDtrControl=DTR_CONTROL_DISABLE;cfg.fRtsControl=RTS_CONTROL_DISABLE;
        cfg.fDsrSensitivity=FALSE;cfg.fNull=FALSE;cfg.fAbortOnError=FALSE;cfg.fErrorChar=FALSE;
        COMMTIMEOUTS tm{MAXDWORD,MAXDWORD,50,0,0};
        if(!SetCommState(port.h,&cfg)||!SetCommTimeouts(port.h,&tm))throw std::runtime_error("cannot configure serial port");
        auto start=GetTickCount64();
        while(stream.received<count && GetTickCount64()-start<timeout){
            char data[256];DWORD got=0;
            if(!ReadFile(port.h,data,sizeof data,&got,nullptr))throw std::runtime_error("serial read failed");
            for(DWORD i=0;i<got&&stream.received<count;++i)stream.feed(data[i],sink);
        }
    }else{
        readRecording(source,stream,sink,count);
    }
    std::cerr<<stream.received<<" samples, "<<stream.rejected<<" invalid lines\n";
    if(live&&stream.received<count){std::cerr<<"serial capture timed out\n";return 124;}
    if(!stream.received||(count&&stream.received<count))return 1;
    return 0;
}
