struct WaveView {
    beat::SamplePtr source;
    int first=0, end=0, anchor=0;
    bool selecting=false;
    std::vector<std::pair<int,int>> peaks;
};
static LRESULT CALLBACK waveMouse(HWND control,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
    auto& state=*reinterpret_cast<WaveView*>(data);
    if(message==WM_LBUTTONDOWN || (message==WM_MOUSEMOVE && state.selecting) || (message==WM_LBUTTONUP && state.selecting)){
        RECT r{};GetClientRect(control,&r);
        int n=int(state.source->pcm.size());
        int x=std::clamp(int((short)LOWORD(l)),0,int(r.right));
        int frame=int(int64_t(x)*n/std::max(1L,r.right));
        if(message==WM_LBUTTONDOWN){state.anchor=frame;state.selecting=true;SetCapture(control);}
        int a=std::min(state.anchor,frame),b=std::max(state.anchor,frame);
        HWND dlg=GetParent(control);
        SetDlgItemInt(dlg,711,a,FALSE);SetDlgItemInt(dlg,712,b,FALSE);
        if(message==WM_LBUTTONUP){state.selecting=false;ReleaseCapture();}
        return 0;
    }
    if(message==WM_CAPTURECHANGED)state.selecting=false;
    return DefSubclassProc(control,message,w,l);
}
static INT_PTR CALLBACK waveDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    auto* view=reinterpret_cast<WaveView*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(msg==WM_INITDIALOG){
        view=reinterpret_cast<WaveView*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);
        HWND canvas=GetDlgItem(dlg,710);RECT r{};GetClientRect(canvas,&r);
        int n=int(view->source->pcm.size()), width=std::max(1L,r.right);
        for(int x=0;x<width;++x){
            int a=int(int64_t(x)*n/width),b=std::max(a+1,int(int64_t(x+1)*n/width));
            auto bounds=std::minmax_element(view->source->pcm.begin()+a,view->source->pcm.begin()+b);
            view->peaks.push_back({*bounds.first,*bounds.second});
        }
        SetWindowSubclass(canvas,waveMouse,1,(DWORD_PTR)view);
        SetDlgItemInt(dlg,711,0,FALSE);SetDlgItemInt(dlg,712,n,FALSE);
        SetDlgItemInt(dlg,713,0,FALSE);SetDlgItemInt(dlg,714,0,FALSE);
        std::wstring info=std::to_wstring(view->source->rate)+L" Hz    /    "+std::to_wstring(n)+L" frames    /    drag across the waveform to keep a region";
        SetDlgItemTextW(dlg,716,info.c_str());return TRUE;
    }
    if(!view)return FALSE;
    if(msg==WM_DRAWITEM && wp==710){
        auto* d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);auto r=d->rcItem;
        fill(d->hDC,r,C_PANEL);int width=r.right-r.left,height=r.bottom-r.top;
        int n=int(view->source->pcm.size());
        RECT sel={LONG(int64_t(view->first)*width/n),0,LONG(int64_t(view->end)*width/n),height};
        fill(d->hDC,sel,RGB(39,76,77));
        HPEN pen=CreatePen(PS_SOLID,1,C_MINT);auto old=SelectObject(d->hDC,pen);
        for(int x=0;x<width && x<int(view->peaks.size());++x){
            auto [a,b]=view->peaks[x];int y=height/2-b*(height/2)/32768;
            MoveToEx(d->hDC,x,y,nullptr);LineTo(d->hDC,x,std::max(y+1,height/2-a*(height/2)/32768));
        }
        SelectObject(d->hDC,old);DeleteObject(pen);return TRUE;
    }
    if(msg==WM_COMMAND){
        int id=LOWORD(wp);
        if((id==711||id==712)&&HIWORD(wp)==EN_CHANGE){
            int n=int(view->source->pcm.size());
            view->first=std::clamp(int(GetDlgItemInt(dlg,711,nullptr,FALSE)),0,n);
            view->end=std::clamp(int(GetDlgItemInt(dlg,712,nullptr,FALSE)),0,n);
            InvalidateRect(GetDlgItem(dlg,710),nullptr,FALSE);return TRUE;
        }
        if(id==IDOK){
            BOOL ok[4]{};int val[4]{};
            for(int i=0;i<4;++i)val[i]=int(GetDlgItemInt(dlg,711+i,&ok[i],FALSE));
            if(!ok[0]||!ok[1]||!ok[2]||!ok[3]||val[2]>30000||val[3]>30000){
                MessageBoxW(dlg,L"Enter valid frame positions and fades from 0 to 30000 ms.",L"Waveform editor",MB_ICONINFORMATION);return TRUE;
            }
            auto sample=beat::editRegion(*view->source,val[0],val[1],val[2],val[3],IsDlgButtonChecked(dlg,715)==BST_CHECKED);
            if(!sample){MessageBoxW(dlg,L"Keep at least two frames inside the waveform.",L"Waveform editor",MB_ICONINFORMATION);return TRUE;}
            pushUndo();EnterCriticalSection(&g_cs);g_proj.ch[g_sel].sample=sample;LeaveCriticalSection(&g_cs);
            g_dirty=true;EndDialog(dlg,IDOK);return TRUE;
        }
    }
    if(msg==WM_CLOSE||(msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDCANCEL);return TRUE;}
    return FALSE;
}

static INT_PTR CALLBACK consoleDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    constexpr int base=1000,stride=10;
    if(msg==WM_INITDIALOG){
        const wchar_t* labels[]={L"Level",L"Pan",L"Echo send",L"Space send",L"Mute",L"Solo"};
        for(int c=0;c<MAXCH;++c){
            const auto& mix=g_proj.ch[c];
            for(int k=-1;k<6;++k){
                RECT bounds={k<0?9:96+k*61,26+c*16,0,0};bounds.right=bounds.left+(k<0?84:k<4?55:45);bounds.bottom=bounds.top+14;
                MapDialogRect(dlg,&bounds);
                const wchar_t* cls=k<0?L"STATIC":k<4?TRACKBAR_CLASSW:L"BUTTON";
                DWORD style=k<0?SS_LEFT:k<4?TBS_NOTICKS|WS_TABSTOP:BS_AUTOCHECKBOX|WS_TABSTOP;
                HWND item=CreateWindowExW(0,cls,k<0?kKindName[c]:L"",WS_CHILD|WS_VISIBLE|style,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,dlg,(HMENU)(INT_PTR)(base+stride*c+k),GetModuleHandleW(nullptr),nullptr);
                SendMessageW(item,WM_SETFONT,SendMessageW(dlg,WM_GETFONT,0,0),TRUE);
                if(k<0)continue;
                std::wstring caption=std::wstring(kKindName[c])+L" "+labels[k];
                if(k<4){
                    SetWindowTextW(item,caption.c_str());
                    const float values[]={mix.vol,(mix.pan+1)*.5f,mix.echoSend,mix.spaceSend};
                    SendMessageW(item,TBM_SETRANGE,TRUE,MAKELPARAM(0,100));
                    SendMessageW(item,TBM_SETPOS,TRUE,std::lround(values[k]*100));
                }else SendMessageW(item,BM_SETCHECK,k==4?!mix.on:mix.solo,0);
            }
        }
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL))){EndDialog(dlg,IDOK);return TRUE;}
    bool slide=msg==WM_HSCROLL && lp;
    if(slide || (msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED)){
        int id=slide?GetDlgCtrlID((HWND)lp):LOWORD(wp);
        if(id<base || id>=base+stride*MAXCH)return FALSE;
        int track=(id-base)/stride,k=(id-base)%stride;
        if(k>5)return FALSE;
        if(!GetWindowLongPtrW(dlg,DWLP_USER)){pushUndo();SetWindowLongPtrW(dlg,DWLP_USER,1);}
        float value=slide?float(SendMessageW((HWND)lp,TBM_GETPOS,0,0))/100:0;
        bool checked=!slide&&IsDlgButtonChecked(dlg,id)==BST_CHECKED;
        EnterCriticalSection(&g_cs);auto& mix=g_proj.ch[track];
        switch(k){case 0:mix.vol=value;break;case 1:mix.pan=value*2-1;break;case 2:mix.echoSend=value;break;
            case 3:mix.spaceSend=value;break;case 4:mix.on=!checked;break;case 5:mix.solo=checked;break;}
        LeaveCriticalSection(&g_cs);g_dirty=true;return TRUE;
    }
    return FALSE;
}

struct PluginJob {
    bool instrument=false, master=false;
    int channel=0;
    std::vector<fs::path> paths;
    fs::path temp;
    HANDLE process{};
    ULONGLONG started=0;
    ~PluginJob(){
        if(process){TerminateProcess(process,8);WaitForSingleObject(process,2000);CloseHandle(process);}
        if(!temp.empty()){std::error_code error;fs::remove_all(temp,error);}
    }
};
static void discoverModules(PluginJob& job,const fs::path& folder,int depth=0){
    std::error_code ec;
    for(fs::directory_iterator it(folder,fs::directory_options::skip_permission_denied,ec),end;it!=end && !ec;it.increment(ec)){
        fs::path p=it->path();
        if(!_wcsicmp(p.extension().c_str(),L".vst3"))job.paths.push_back(p);
        else if(depth<3 && it->is_directory(ec) && !it->is_symlink(ec))discoverModules(job,p,depth+1);
    }
}
static bool startPluginJob(PluginJob& job,const fs::path& module){
    wchar_t exe[32768]{};
    if(!GetModuleFileNameW(nullptr,exe,32768))return false;
    GUID guid{};if(FAILED(CoCreateGuid(&guid)))return false;
    wchar_t token[50]{};StringFromGUID2(guid,token,50);
    auto dir=fs::temp_directory_path()/token;
    if(!fs::create_directory(dir))return false;job.temp=dir;
    if(!job.instrument){
        auto src=g_proj.ch[job.channel].sample;
        if(!src)return false;
        FILE* f=_wfopen((dir/L"input.wav").c_str(),L"wb");
        if(!f)return false;
        bool ok=beat::writeMonoWave(f,*src);if(fclose(f)||!ok)return false;
    }
    auto quote=[](const fs::path& p){return L"\""+p.wstring()+L"\"";};
    std::wstring cmd=quote(exe)+L" --plugin-render "+quote(module)+L" "+quote(dir/L"input.wav")+L" "+quote(dir/L"output.wav")+L" "
        +std::to_wstring(isDrum(job.channel)?60:channelRootMidi(job.channel))+L" "+std::to_wstring(g_proj.tempo)+(job.instrument?L" instrument":L" effect");
    PROCESS_INFORMATION pi{};STARTUPINFOW si{};si.cb=sizeof(si);
    if(!CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))return false;
    CloseHandle(pi.hThread);job.process=pi.hProcess;job.started=GetTickCount64();return true;
}
static INT_PTR CALLBACK pluginDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    auto job=reinterpret_cast<PluginJob*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(msg==WM_INITDIALOG){
        job=reinterpret_cast<PluginJob*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);
        wchar_t folder[32768]{};if(GetEnvironmentVariableW(L"CommonProgramFiles",folder,32768))discoverModules(*job,fs::path(folder)/L"VST3");
        std::sort(job->paths.begin(),job->paths.end());
        for(const auto& p:job->paths)SendDlgItemMessageW(dlg,730,CB_ADDSTRING,0,(LPARAM)p.filename().c_str());
        if(!job->paths.empty())SendDlgItemMessageW(dlg,730,CB_SETCURSEL,0,0);
        SetDlgItemTextW(dlg,732,job->instrument?L"Render a one-second root note plus release using the instrument's startup sound.":L"Process the track's source waveform with the effect's startup settings.");
        if(job->master){
            SetWindowTextW(dlg,L"Live master VST3");
            SetDlgItemTextW(dlg,IDOK,L"Load");
            SetDlgItemTextW(dlg,732,L"Load a stereo effect for playback and full-mix exports. Uses the default patch for this session.");
        }
        return TRUE;
    }
    if(!job)return FALSE;
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDCANCEL);return TRUE;}
    if(msg==WM_COMMAND && LOWORD(wp)==731 && !job->process){
        auto path=pickFile(dlg,false,L"VST 3 module\0*.vst3\0",L"vst3",L"Choose an x64 VST 3 module");
        if(!path.empty()){job->paths.emplace_back(path);int index=(int)SendDlgItemMessageW(dlg,730,CB_ADDSTRING,0,(LPARAM)path.c_str());SendDlgItemMessageW(dlg,730,CB_SETCURSEL,index,0);}
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==IDOK && !job->process){
        int i=(int)SendDlgItemMessageW(dlg,730,CB_GETCURSEL,0,0);
        if(i<0||i>=int(job->paths.size()))return TRUE;
        if(job->master){
            auto candidate=std::make_unique<MasterInsert>();
            bool loaded=false;
            try{loaded=candidate->open(job->paths[i]);}catch(const std::exception&){}
            if(!loaded){MessageBoxW(dlg,L"Choose a float32 stereo VST3 effect with a main input and output.",L"Unsupported effect",MB_ICONINFORMATION);return TRUE;}
            fs::path path=job->paths[i];
            EnterCriticalSection(&g_cs);
            masterInsert.swap(candidate);masterModule.swap(path);masterFailed=false;masterBypassed=false;
            LeaveCriticalSection(&g_cs);
            EndDialog(dlg,IDOK);return TRUE;
        }
        bool started=false;try{started=startPluginJob(*job,job->paths[i]);}catch(const std::exception&){}
        if(!started){MessageBoxW(dlg,L"Could not start the plug-in worker.",L"Ribbon Studio",MB_ICONWARNING);EndDialog(dlg,IDCANCEL);return TRUE;}
        for(int id:{730,731,IDOK})EnableWindow(GetDlgItem(dlg,id),FALSE);
        SetDlgItemTextW(dlg,732,L"Rendering audio. Cancel keeps the current track sample.");SetTimer(dlg,1,100,nullptr);return TRUE;
    }
    if(msg==WM_TIMER && job->process){
        if(WaitForSingleObject(job->process,0)==WAIT_TIMEOUT){
            if(GetTickCount64()-job->started<60000)return TRUE;
            KillTimer(dlg,1);MessageBoxW(dlg,L"The plug-in timed out. Your track is unchanged.",L"Ribbon Studio",MB_ICONWARNING);EndDialog(dlg,IDCANCEL);return TRUE;
        }
        KillTimer(dlg,1);DWORD code=1;GetExitCodeProcess(job->process,&code);
        CloseHandle(job->process);job->process=nullptr;
        beat::SamplePtr output;
        if(!code){FILE* f=_wfopen((job->temp/L"output.wav").c_str(),L"rb");if(f){output=beat::readWave(f);fclose(f);}}
        if(!output){MessageBoxW(dlg,L"This module did not render. Check the instrument/effect type and mono or stereo main bus. Your track is unchanged.",L"Ribbon Studio",MB_ICONWARNING);EndDialog(dlg,IDCANCEL);return TRUE;}
        pushUndo();EnterCriticalSection(&g_cs);auto& ch=g_proj.ch[job->channel];ch.sample=output;
        if(job->instrument){ch.reverse=false;ch.fitBeats=0;}
        LeaveCriticalSection(&g_cs);g_dirty=true;EndDialog(dlg,IDOK);return TRUE;
    }
    return FALSE;
}
static bool workstationCommand(HWND owner,int cmd){
    if(cmd>=3381 && cmd<=3383){
        if(cmd==3381){
            PluginJob job;job.master=true;
            DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(208),owner,pluginDialog,(LPARAM)&job);
        }else if(!masterInsert){setToast(L"Load a master effect first");return true;}
        else if(cmd==3382){EnterCriticalSection(&g_cs);masterBypassed=!masterBypassed;LeaveCriticalSection(&g_cs);}
        else{
            std::unique_ptr<MasterInsert> old;
            EnterCriticalSection(&g_cs);masterInsert.swap(old);masterModule.clear();masterBypassed=false;masterFailed=false;LeaveCriticalSection(&g_cs);
        }
        HMENU menu=GetMenu(owner);
        CheckMenuItem(menu,3382,MF_BYCOMMAND|(masterBypassed?MF_CHECKED:MF_UNCHECKED));
        std::wstring label=L"Live master: ";label+=masterInsert?masterModule.filename().wstring():L"none";
        if(masterBypassed)label+=L" (bypassed)";
        const std::wstring action=masterInsert?L"Change live master VST3 ("+masterModule.filename().wstring()+L")...":L"Load live master VST3 effect...";
        ModifyMenuW(menu,3381,MF_BYCOMMAND|MF_STRING,3381,action.c_str());
        DrawMenuBar(owner);
        setToast(label.c_str(),5000);return true;
    }
    if(cmd<3360||cmd>3363)return false;
    if(cmd==3360){DialogBoxW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(207),owner,consoleDialog);return true;}
    if(g_importBusy || g_recording){setToast(L"Finish recording or loading audio before editing the sample");return true;}
    auto src=g_proj.ch[g_sel].sample;
    if(cmd!=3363 && !src){setToast(L"Load a WAV or record a take onto this track first");return true;}
    if(cmd==3361){
        WaveView view{src};DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(206),owner,waveDialog,(LPARAM)&view);
    }else{
        PluginJob job;job.instrument=cmd==3363;job.channel=g_sel;
        if(DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(208),owner,pluginDialog,(LPARAM)&job)==IDOK)setToast(L"Plug-in audio applied. Ctrl+Z to undo.");
    }
    return true;
}
