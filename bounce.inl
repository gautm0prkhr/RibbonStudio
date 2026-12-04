
static std::thread g_exportThread;
static std::atomic<bool> g_exportBusy{false};
static constexpr UINT exportDone=WM_APP+11;
static std::wstring g_encoder;

static bool runEncoder(const std::wstring& exe,const fs::path& input,const fs::path& output) {
    std::wstring cmd=L"\""+exe+L"\" -nostdin -hide_banner -loglevel error -y -i \""+input.wstring()+L"\" -codec:a libmp3lame -b:a 192k -f mp3 \""+output.wstring()+L"\"";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))return false;
    WaitForSingleObject(pi.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return code==0;
}
static bool bounce(const fs::path& target,const Project& p,int mode,const std::wstring& encoder,const fs::path& effect) {
    // Fresh staging directory beside the destination keeps partial results private.
    fs::path stage=target.wstring()+L".stage."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
    if(!fs::create_directory(stage))return false;
    struct Cleanup{fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}}cleanup{stage};
    if(mode==2){
        for(int c=0;c<MAXCH;++c){
            Project solo=p;
            for(int i=0;i<MAXCH;++i){solo.ch[i].solo=false;solo.ch[i].on=i==c&&isChannelAudible(p,c);}
            auto file=stage/(std::to_wstring(c+1)+L"-"+kKindName[c]+L".wav");
            if(!renderWave(file.c_str(),solo))return false;
        }
        return MoveFileW(stage.c_str(),target.c_str())!=0;
    }
    fs::path audio=stage/L"mix.wav";
    if(!renderWave(audio.c_str(),p))return false;
    if(!effect.empty()){
        auto printed=stage/L"processed.wav";
        if(!printMasterInsert(effect,audio,printed,p.tempo))return false;
        audio=printed;
    }
    if(mode==1){
        fs::path mp3=stage/L"mix.mp3";
        if(!runEncoder(encoder,audio,mp3))return false;
        audio=mp3;
    }
    return MoveFileExW(audio.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING)!=0;
}
static void startExport(const wchar_t* path,const Project& p,int mode) {
    if(g_exportBusy){setToast(L"An export is already running");return;}
    if(g_exportThread.joinable())g_exportThread.join();
    fs::path effect;
    EnterCriticalSection(&g_cs);
    if(masterInsert && !masterBypassed && !masterFailed)effect=masterModule;
    LeaveCriticalSection(&g_cs);
    g_exportBusy=true;
    g_exportThread=std::thread([p,effect,target=fs::path(path),mode,encoder=g_encoder,hwnd=g_main]{
        bool ok=false;
        try{ok=bounce(target,p,mode,encoder,effect);}catch(const std::exception&){}
        g_exportBusy=false;PostMessageW(hwnd,exportDone,ok,0);
    });
    setToast(L"Rendering in background");
}
