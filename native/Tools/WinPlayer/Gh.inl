// Optional. Commands are constructed by the signed catalogue service. Never
// execute a shell or take an executable, path or raw command from the web UI.
inline wstring quotedArg(std::wstring_view s){
    wstring out=L"\"";size_t slash=0;
    for(wchar_t c:s){
        if(c==L'\\'){++slash;continue;}
        out.append(c==L'"'?slash*2+1:slash,L'\\');slash=0;out+=c;
    }
    out.append(slash*2,L'\\');out+=L'"';return out;
}
inline Run cli(fs::path scratch){
    auto binary=tool();require(!binary.empty(),"没有找到 GitHub CLI，可以使用网页投稿。");
    return [scratch,binary](const Args& args,const char* reason){
        wstring command=quotedArg(binary.native());
        for(const auto& arg:args)command+=L" "+quotedArg(wide(arg));
        auto name=scratch/("reply-"+nonce()+".json");
        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};
        struct Descriptor {
            HANDLE h=INVALID_HANDLE_VALUE;
            void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=INVALID_HANDLE_VALUE;}
            ~Descriptor(){close();}
        };
        Descriptor out{CreateFileW(name.c_str(),GENERIC_WRITE,0,&sa,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,nullptr)};
        Descriptor null{CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr)};
        require(out.h!=INVALID_HANDLE_VALUE&&null.h!=INVALID_HANDLE_VALUE,"无法准备投稿。");
        std::map<wstring,wstring> vars={{L"GH_HOST",L"github.com"},{L"GH_PROMPT_DISABLED",L"1"},
            {L"GH_NO_UPDATE_NOTIFIER",L"1"},{L"GH_NO_EXTENSION_UPDATE_NOTIFIER",L"1"},
            {L"GH_PROGRESS_DISABLED",L"1"},{L"NO_COLOR",L"1"}};
        for(auto key:{L"APPDATA",L"LOCALAPPDATA",L"USERPROFILE",L"SYSTEMROOT",L"TEMP",L"TMP",L"PROGRAMDATA"}){
            wstring s(32768,0);DWORD n=GetEnvironmentVariableW(key,s.data(),DWORD(s.size()));
            if(n&&n<s.size()){s.resize(n);vars[key]=s;}
        }
        vars[L"PATH"]=vars[L"SYSTEMROOT"]+L"\\System32;"+binary.parent_path().native();
        wstring env;for(auto& [k,v]:vars){env+=k+L"="+v;env.push_back(0);}env.push_back(0);
        STARTUPINFOW si{sizeof(STARTUPINFOW)};si.dwFlags=STARTF_USESTDHANDLES;
        si.hStdOutput=out.h;si.hStdInput=si.hStdError=null.h;PROCESS_INFORMATION info{};
        require(CreateProcessW(binary.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_UNICODE_ENVIRONMENT|CREATE_NO_WINDOW,
                env.data(),scratch.c_str(),&si,&info),"无法启动 GitHub CLI。");
        Descriptor process{info.hProcess},thread{info.hThread};out.close();null.close();
        DWORD ms=args.size()>1&&args[0]=="release"&&args[1]=="create"?1800000:65000;
        if(WaitForSingleObject(process.h,ms)!=WAIT_OBJECT_0){
            TerminateProcess(process.h,1);
            throw std::runtime_error("GitHub 响应超时，请核实仓库中的状态。");
        }
        DWORD code=1;require(GetExitCodeProcess(process.h,&code)&&!code,reason);
        string result;if(fs::file_size(name))result=air_seal::readFile(name,2*M);
        while(!result.empty()&&(result.back()=='\n'||result.back()=='\r'))result.pop_back();
        return result;
    };
}
