// Project-local stores. Revisions cover manifests, source and tests.
static void plainEntry(const P& p){
    auto flags=GetFileAttributesW(p.c_str());
    require(flags!=INVALID_FILE_ATTRIBUTES && !(flags&FILE_ATTRIBUTE_REPARSE_POINT),"missing or redirected entry: "+utf(p));
}
static P storeDir(const P& parent,const char* name){
    P p=parent/name;fs::create_directory(p);plainEntry(p);require(fs::is_directory(p),"expected directory");return p;
}
static bool digestId(const S& s){return s.size()==64 && s.find_first_not_of("0123456789abcdef")==S::npos;}
static P destination(const P& p){
    auto abs=fs::absolute(p).lexically_normal();
    require(!fs::exists(abs) && fs::is_directory(abs.parent_path()),"choose a new directory in an existing parent");
    return abs;
}
static J projectTree(P from,const P& copy={}){
    J files=J::object();
    auto add=[&](const P& entry){
        plainEntry(entry);require(fs::is_regular_file(entry),"expected regular project file");
        auto relative=entry.lexically_relative(from);
        auto data=read(entry);
        auto key=utf(relative);std::replace(key.begin(),key.end(),'\','/');
        files[key]=hex(hash(data));
        if(!copy.empty())put(copy/relative,data);
    };
    for(auto name:{"Bonfort.toml","Bonfort.lock"})if(fs::exists(from/name))add(from/name);
    require(files.contains("Bonfort.toml"),"missing project manifest");
    for(auto name:{"src","tests"}){
        auto dir=from/name;
        if(!fs::exists(dir))continue;
        plainEntry(dir);
        for(auto& item:fs::recursive_directory_iterator(dir)){
            plainEntry(item.path());
            if(!item.is_directory())add(item.path());
        }
    }
    return files;
}
static J revision(const P& revisions,const S& id){
    require(digestId(id),"expected a full revision id");
    P dir=revisions/id;plainEntry(dir);plainEntry(dir/"revision.json");
    auto data=read(dir/"revision.json");
    require(hex(hash(data))==id,"revision metadata checksum mismatch");
    return J::parse(data);
}
static int historyCLI(const Args& args){
    require(!root.empty() && !args.empty(),"use history status, commit MESSAGE, log, or restore ID NEW_DIR in a project");
    auto dir=storeDir(storeDir(root,".bonfort"),"history");
    auto revisions=storeDir(dir,"revisions");
    auto headFile=dir/"HEAD"; S cmd=utf(args[0]);
    struct Guard{HANDLE h;~Guard(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
    Guard guard{CreateFileW((dir/"store.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    require(guard.h!=INVALID_HANDLE_VALUE,"history is busy; retry");
    S head;
    if(fs::exists(headFile)){plainEntry(headFile);head=read(headFile,64);require(digestId(head),"invalid history HEAD");}
    if(cmd=="log" && args.size()==1){
        while(!head.empty()){auto meta=revision(revisions,head);std::cout<<head<<"  "<<meta.at("message").get<S>()<<"\n";head=meta.at("parent").get<S>();}
        return 0;
    }
    if(cmd=="restore" && args.size()==3){
        auto id=utf(args[1]);auto meta=revision(revisions,id);auto dest=destination(args[2]);
        Work work(dest.parent_path());auto tree=work.dir/"tree";fs::create_directory(tree);
        auto src=revisions/id/"tree";plainEntry(src);
        require(projectTree(src,tree)==meta.at("files"),"revision content checksum mismatch");
        fs::rename(tree,dest);std::cout<<utf(dest)<<"\n";return 0;
    }
    bool committing=cmd=="commit" && args.size()==2;
    require(committing || (cmd=="status" && args.size()==1),"invalid history command");
    auto old=head.empty()?J::object():revision(revisions,head).at("files");
    if(!committing){
        auto now=projectTree(root);if(old==now){std::cout<<"clean\n";return 0;}
        for(auto& [n,h]:now.items())if(!old.contains(n)||old[n]!=h)std::cout<<(old.contains(n)?"M ":"A ")<<n<<"\n";
        for(auto& [n,h]:old.items())if(!now.contains(n))std::cout<<"D "<<n<<"\n";
        return 0;
    }
    auto msg=utf(args[1]);require(!msg.empty() && msg.size()<=512 && msg.find_first_of("\r\n")==S::npos,"expected a short single-line commit message");
    Work work(revisions);auto dirNew=work.dir/"revision";fs::create_directories(dirNew/"tree");
    auto files=projectTree(root,dirNew/"tree");require(files!=old,"nothing to commit");
    auto meta=J{{"format",1},{"parent",head},{"message",msg},{"files",files}}.dump();
    auto id=hex(hash(meta));put(dirNew/"revision.json",meta);
    if(!fs::exists(revisions/id))fs::rename(dirNew,revisions/id);
    else{revision(revisions,id);require(projectTree(revisions/id/"tree")==files,"existing revision damaged");}
    put(headFile,id);std::cout<<id<<"\n";return 0;
}

static void writeEnv(const P& dir,Project& p){
    put(dir/"Bonfort.toml",render(p.m));put(dir/"Bonfort.lock",render(p.lock));
    fs::create_directory(dir/"modules");
    for(auto& [n,data]:p.modules)put(dir/"modules"/(n+".nux"),data);
    put(dir/"seal",hex(hash(render(p.m)))+hex(hash(render(p.lock))));
}
static int projectEnv(const S& cmd,const Args& args,const P& base){
    require(!root.empty() && !args.empty(),"expected a Bonfort project and environment command");
    S action=utf(args[0]);
    if(cmd=="pkg"){
        require(action=="vendor" && args.size()==2,"use nux pkg vendor NEW_DIR");
        P dest=destination(args[1]);Project p(parse(root/"Bonfort.toml"));p.verify();
        Work work(dest.parent_path());auto tree=work.dir/"bundle";fs::create_directory(tree);writeEnv(tree,p);
        fs::rename(tree,dest);std::cout<<utf(dest)<<"\n";return 0;
    }
    auto envs=storeDir(storeDir(root,".bonfort"),"envs");
    if(action=="list" && args.size()==1){
        std::set<S> entries;for(auto& it:fs::directory_iterator(envs))if(it.is_directory() && fs::exists(it.path()/"seal"))entries.insert(utf(it.path().filename()));
        for(auto& n:entries)std::cout<<n<<"\n";return 0;
    }
    require(args.size()>=2,"expected environment name");
    S name=ident(utf(args[1]));auto dir=envs/name;
    if((action=="create" && args.size()==2)||(action=="import" && args.size()==3)){
        require(!fs::exists(dir),"environment already exists");
        Work work(envs);auto tree=work.dir/"new";fs::create_directory(tree);
        if(action=="import"){frozen=fs::canonical(args[2]);plainEntry(frozen);}
        Project p(parse(root/"Bonfort.toml"));p.verify();
        if(action=="import")require(p.m==validate(parse(root/"Bonfort.toml")),"bundle manifest does not match project");
        writeEnv(tree,p);fs::rename(tree,dir);std::cout<<utf(dir)<<"\n";return 0;
    }
    plainEntry(dir);frozen=dir;Project p(parse(root/"Bonfort.toml"));p.verify();
    if(action=="packages" && args.size()==2){std::cout<<render(p.lock);return 0;}
    bool shell=action=="shell" && args.size()==2;
    bool exec=action=="exec" && args.size()>=3;
    require(shell||exec,"use env create/list/packages/exec/shell/import");
    auto projectRoot=fs::canonical(root).wstring();
    _wputenv_s(L"NUX_ENV_ROOT",projectRoot.c_str());_wputenv_s(L"NUX_ENV_NAME",dir.filename().c_str());
    _wputenv_s(L"NUX_COMPILER",(base/"native/out/nux.exe").c_str());_wputenv_s(L"NUX_LLVM_BIN",(base/"llvm").c_str());
    _wputenv_s(L"BONFORT_MODULES",(dir/"modules").c_str());
    if(shell){
        auto current=_wgetenv(L"PATH");auto paths=base.wstring()+L";"+(current?current:L"");_wputenv_s(L"PATH",paths.c_str());
        std::cout<<"Nux environment "<<name<<" (type exit to leave)\n";
        return run(P(_wgetenv(L"SystemRoot"))/"System32/WindowsPowerShell/v1.0/powershell.exe",{"-NoLogo","-NoProfile"});
    }
    S op=utf(args[2]);require(op=="run"||op=="build"||op=="check"||op=="inspect"||op=="test","expected a project build, check, inspect, run or test command");
    return run(base/"bonfort.exe",Args(args.begin()+2,args.end()));
}

