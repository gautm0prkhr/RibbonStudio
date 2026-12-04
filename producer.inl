#include "warp.h"
static constexpr UINT sampleDone=WM_APP+12;
static std::thread g_importThread,g_saveThread;
static std::atomic<bool> g_importBusy{false},g_saveBusy{false};
static beat::SamplePtr g_imported;
static bool g_recording=false,g_midiRecord=false;
static int g_recordTrack=0;
static HMIDIIN g_midiIn{};

static std::wstring g_capturePath;
static std::wstring pickFile(HWND owner,bool save,const wchar_t* filter,const wchar_t* ext,const wchar_t* title) {
    wchar_t name[32768]{};
    OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=owner;o.lpstrFile=name;o.nMaxFile=32768;
    o.lpstrFilter=filter;o.lpstrDefExt=ext;o.lpstrTitle=title;
    o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (save?GetSaveFileNameW(&o):GetOpenFileNameW(&o))?name:L"";
}
#include "exchange.inl"
static std::wstring recoveryPath() {
    wchar_t dir[32768]{};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",dir,32768);
    if(!n||n>=32768)return {};
    auto folder=fs::path(dir)/L"Ribbon Studio";
    if(!CreateDirectoryW(folder.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return {};
    return (folder/L"Recovery.rib").wstring();
}
static bool g_dirty=false;
static void autosave() {
    if(!g_dirty||g_saveBusy)return;
    if(g_saveThread.joinable())g_saveThread.join();
    auto path=recoveryPath();if(path.empty())return;
    Project snap=g_proj;g_dirty=false;g_saveBusy=true;
    g_saveThread=std::thread([path,snap,hwnd=g_main]{
        bool ok=writeProject(path.c_str(),snap);
        if(!ok)PostMessageW(hwnd,WM_APP+13,0,0);
        g_saveBusy=false;
    });
}
static void importWave(HWND hwnd,const std::wstring& path,int channel) {
    if(path.empty())return;
    if(g_importBusy){setToast(L"A sample is loading");return;}
    if(g_importThread.joinable())g_importThread.join();
    g_importBusy=true;
    g_importThread=std::thread([hwnd,path,channel]{
        FILE* f=_wfopen(path.c_str(),L"rb");
        try{g_imported=beat::readWave(f);}catch(const std::exception&){g_imported.reset();}
        if(f)fclose(f);
        PostMessageW(hwnd,sampleDone,channel,0);
    });
}
static void capture(HWND hwnd) {
    if(!g_recording){
        if(g_importBusy){setToast(L"Wait for the sample import");return;}
        auto path=pickFile(hwnd,true,L"WAV recording\0*.wav\0",L"wav",L"Save microphone take");
        if(path.empty())return;
        if(mciSendStringW(L"open new type waveaudio alias ribbon_take",nullptr,0,nullptr)||
           mciSendStringW(L"set ribbon_take time format milliseconds alignment 2 bitspersample 16 samplespersec 44100 channels 1 bytespersec 88200",nullptr,0,nullptr)||
           mciSendStringW(L"record ribbon_take to 30000",nullptr,0,nullptr)){
            mciSendStringW(L"close ribbon_take",nullptr,0,nullptr);setToast(L"Could not open the default recording input");return;
        }
        g_capturePath=path;g_recordTrack=g_sel;g_recording=true;
        SetTimer(hwnd,3,30000,nullptr);setToast(L"Recording microphone - F9 to finish (30 seconds maximum)",30000);
    }else{
        KillTimer(hwnd,3);mciSendStringW(L"stop ribbon_take",nullptr,0,nullptr);
        auto save=L"save ribbon_take \""+g_capturePath+L"\"";
        bool ok=mciSendStringW(save.c_str(),nullptr,0,nullptr)==0;
        mciSendStringW(L"close ribbon_take",nullptr,0,nullptr);g_recording=false;
        if(ok){importWave(hwnd,g_capturePath,g_recordTrack);setToast(L"Take saved");}
        else setToast(L"Recording could not be saved");
    }
}
static int learnSlot=-1, lastCcSlot=-1;
static ULONGLONG lastCcTime=0;
static Pickup pickups[MidiBindings::slots];
static void resetPickup(){for(auto& knob:pickups)knob={};lastCcSlot=-1;learnSlot=-1;}
static void controllerMove(int channel,int cc,int value){
    if(learnSlot>=0){
        pushUndo();g_proj.bindings.bind(learnSlot,channel,cc);pickups[learnSlot]={};
        pickups[learnSlot].previous=value;learnSlot=-1;g_dirty=true;setToast(L"Knob mapped. Move through the current value to take control.");return;
    }
    int key=1+channel*128+cc;
    for(int slot=0;slot<MidiBindings::slots;++slot){
        if(g_proj.bindings.key[slot]!=key)continue;
        int control=slot%4;
        float* target=&g_proj.master;
        if(slot!=MidiBindings::master){
            auto& ch=g_proj.ch[slot/4];float* params[]={&ch.vol,&ch.pan,&ch.echoSend,&ch.spaceSend};target=params[control];
        }
        bool pan=slot!=MidiBindings::master && control==1;
        int current=int(std::lround((pan?(*target+1.f)*.5f:*target)*127));
        if(!pickups[slot].accept(value,current))return;
        auto now=GetTickCount64();
        if(lastCcSlot!=slot || now-lastCcTime>600)pushUndo();
        lastCcTime=now;lastCcSlot=slot;EnterCriticalSection(&g_cs);
        *target=pan?2.f*value/127.f-1:value/127.f;LeaveCriticalSection(&g_cs);g_dirty=true;return;
    }
}
static void midiEvent(DWORD data) {
    if(g_midiOut)midiOutShortMsg(g_midiOut,data);
    int type=data&0xf0,note=(data>>8)&127,vel=(data>>16)&127;
    if(type==0xb0){controllerMove(data&15,note,vel);return;}
    int inputKey=((data&15)<<7)|note;
    if(type==0x80 || (type==0x90&&!vel)){
        EnterCriticalSection(&g_cs);
        for(auto& voice:g_liveEngine.voices)if(voice.active&&voice.inputKey==inputKey){
            voice.gateFrames=0;voice.release=128;voice.inputKey=-1;
        }
        LeaveCriticalSection(&g_cs);return;
    }
    if(type!=0x90)return;
    int c=g_sel;
    int off=std::clamp(note-channelRootMidi(c),MIN_OFF,MAX_OFF);
    if(g_midiRecord && g_playing)pushUndo();
    EnterCriticalSection(&g_cs);
    auto& voice=g_liveEngine.playNote(g_proj,c,isDrum(c)?60:note,vel,false,isDrum(c)?0:0x3fffffff);
    if(!isDrum(c))voice.inputKey=inputKey;
    if(g_midiRecord&&g_playing&&g_displayStep>=0){
        int pat=(int)g_displayPat,step=(int)g_displayStep;
        if(g_smpLeft<beat::frames(g_proj.tempo,g_proj.swing,step)/2){step=g_stepCursor;pat=g_proj.songMode?g_proj.arrangement.pattern(g_songPosition):g_proj.curPat;}
        auto& row=g_proj.pat[pat].tr[c];auto& d=row.detail[step];
        if(!isDrum(c)&&(row.steps&(1u<<step))&&row.off[step]!=off){
            for(auto& n:d.harmony)if(!n.velocity||n.pitch==off){n={(signed char)off,(unsigned char)vel,1};break;}
        }else{row.steps|=1u<<step;row.off[step]=(signed char)off;d.velocity=(unsigned char)vel;}
        g_dirty=true;
    }
    LeaveCriticalSection(&g_cs);
}
static void closeMidi(){
    if(g_midiIn){midiInStop(g_midiIn);midiInReset(g_midiIn);midiInClose(g_midiIn);g_midiIn=nullptr;}
    stopHardwareMidi();
}
static HMENU deviceList(int type) {
    HMENU menu=CreatePopupMenu();
    UINT base=type==0?4000:type==1?4200:4400;
    AppendMenuW(menu,MF_STRING,base,type==0?L"Windows default":L"Off");
    UINT count=type==0?waveOutGetNumDevs():type==1?midiInGetNumDevs():midiOutGetNumDevs();
    for(UINT i=0;i<std::min(count,UINT(128));++i){
        WAVEOUTCAPSW audio{};MIDIINCAPSW in{};MIDIOUTCAPSW out{};
        if(type==0 && waveOutGetDevCapsW(i,&audio,sizeof(audio))==0)AppendMenuW(menu,MF_STRING,base+1+i,audio.szPname);
        if(type==1 && midiInGetDevCapsW(i,&in,sizeof(in))==0)AppendMenuW(menu,MF_STRING,base+1+i,in.szPname);
        if(type==2 && midiOutGetDevCapsW(i,&out,sizeof(out))==0)AppendMenuW(menu,MF_STRING,base+1+i,out.szPname);
    }
    if(type==0)AppendMenuW(menu,MF_STRING,3350,L"WASAPI shared (default endpoint)");
    return menu;
}
static void configureAudio(UINT device,int frames,bool wasapi) {
    UINT old=g_output;int previous=g_bufferFrames;bool oldApi=g_useWasapi;
    shutdownAudioEngine();g_useWasapi=wasapi;g_output=device;g_bufferFrames=frames;
    if(!initAudioEngine()){
        shutdownAudioEngine();g_useWasapi=oldApi;g_output=old;g_bufferFrames=previous;initAudioEngine();
        setToast(L"Audio configuration failed; previous setting restored");
    }else setToast(L"Audio output ready");
}
static void producerMenus(HMENU root) {
    HMENU project=CreatePopupMenu(),edit=CreatePopupMenu(),sample=CreatePopupMenu(),audio=CreatePopupMenu();
    AppendMenuW(root,MF_POPUP,(UINT_PTR)project,L"&Project");
    AppendMenuW(project,MF_STRING,3300,L"Recover autosave...");
    AppendMenuW(project,MF_STRING,3301,L"Export MP3...");
    AppendMenuW(project,MF_STRING,3302,L"Export track stems...");
    AppendMenuW(project,MF_STRING,3316,L"Export MIDI file...");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)edit,L"&Edit");
    AppendMenuW(edit,MF_STRING,3303,L"Undo\tCtrl+Z");
    AppendMenuW(edit,MF_STRING,3304,L"Redo\tCtrl+Y");
    AppendMenuW(edit,MF_STRING,3305,L"Piano roll...\tF7");
    AppendMenuW(edit,MF_STRING,3380,L"Track volume automation...");
    AppendMenuW(edit,MF_STRING,3306,L"Song arrangement...\tF8");
    HMENU meter=CreatePopupMenu();
    for(int n=2;n<=4;++n)AppendMenuW(meter,MF_STRING,3330+n,(std::to_wstring(n)+L"/4").c_str());
    AppendMenuW(edit,MF_POPUP,(UINT_PTR)meter,L"Time signature");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)sample,L"S&amples");
    AppendMenuW(sample,MF_STRING,3307,L"Browse WAV for selected track...");
    AppendMenuW(sample,MF_STRING,3361,L"Waveform editor...");
    AppendMenuW(sample,MF_STRING,3362,L"Process sample with VST 3 effect...");
    AppendMenuW(sample,MF_STRING,3363,L"Sample a VST 3 instrument...");
    AppendMenuW(sample,MF_STRING,3308,L"Restore synthesized instrument");
    AppendMenuW(sample,MF_STRING,3309,L"Reverse sample playback");
    AppendMenuW(sample,MF_STRING,3310,L"Fit sample to one bar (repitch)");
    AppendMenuW(sample,MF_STRING,3338,L"Warp to one bar (preserve pitch)");
    AppendMenuW(sample,MF_STRING,3311,L"Use original sample speed");
    AppendMenuW(sample,MF_STRING,3312,L"Start / finish microphone take...\tF9");
    AppendMenuW(sample,MF_STRING,3317,L"Save drum kit...");
    AppendMenuW(sample,MF_STRING,3318,L"Load drum kit...");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)audio,L"&Devices");
    AppendMenuW(audio,MF_POPUP,(UINT_PTR)deviceList(0),L"Audio output");
    AppendMenuW(audio,MF_POPUP,(UINT_PTR)deviceList(1),L"MIDI input");
    AppendMenuW(audio,MF_POPUP,(UINT_PTR)deviceList(2),L"MIDI sequence + thru output");
    HMENU learn=CreatePopupMenu();
    const wchar_t* targets[]={L"Selected track volume",L"Selected track pan",L"Selected track echo send",L"Selected track space send",L"Master volume",L"Cancel learning",L"Clear all mappings"};
    for(int k=0;k<7;++k)AppendMenuW(learn,MF_STRING,3370+k,targets[k]);
    AppendMenuW(audio,MF_POPUP,(UINT_PTR)learn,L"MIDI learn");
    AppendMenuW(audio,MF_STRING,3313,L"Record MIDI steps on/off");
    HMENU latency=CreatePopupMenu();
    for(int i=0;i<3;++i)AppendMenuW(latency,MF_STRING,3340+i,(std::to_wstring(256<<i)+L" frames").c_str());
    AppendMenuW(audio,MF_POPUP,(UINT_PTR)latency,L"Audio buffer size");
}
static bool producerCommand(HWND hwnd,int cmd) {
    if(cmd>=3370&&cmd<=3376){
        if(cmd==3376){pushUndo();g_proj.bindings={};resetPickup();setToast(L"MIDI mappings cleared");}
        else if(cmd==3375){learnSlot=-1;setToast(L"MIDI learn canceled");}
        else{learnSlot=cmd==3374?MidiBindings::master:g_sel*4+cmd-3370;setToast(L"Move a MIDI knob or fader to assign it",9000);}
        return true;
    }
    if(cmd>=4000&&cmd<=4128){configureAudio(cmd==4000?WAVE_MAPPER:cmd-4001,g_bufferFrames,false);return true;}
    if(cmd>=4200&&cmd<=4328){
        resetPickup();
        EnterCriticalSection(&g_cs);
        for(auto& v:g_liveEngine.voices)if(v.active&&v.inputKey>=0){v.release=128;v.gateFrames=0;v.inputKey=-1;}
        LeaveCriticalSection(&g_cs);
        if(g_midiIn){midiInStop(g_midiIn);midiInReset(g_midiIn);midiInClose(g_midiIn);g_midiIn=nullptr;}
        if(cmd!=4200 && (midiInOpen(&g_midiIn,cmd-4201,(DWORD_PTR)hwnd,0,CALLBACK_WINDOW)||midiInStart(g_midiIn)))setToast(L"MIDI input unavailable");
        return true;
    }
    if(cmd>=4400&&cmd<=4528){
        stopHardwareMidi();
        if(cmd!=4400&&midiOutOpen(&g_midiOut,cmd-4401,0,0,CALLBACK_NULL))setToast(L"MIDI output unavailable");
        else if(g_midiOut){midiRunning=true;midiWorker=std::thread(sendHardwareNotes);}
        return true;
    }
    if(cmd>=3340&&cmd<=3342){configureAudio(g_output,256<<(cmd-3340),g_useWasapi);return true;}
    if(cmd>=3332&&cmd<=3334){
        pushUndo();EnterCriticalSection(&g_cs);g_proj.beats=cmd-3330;LeaveCriticalSection(&g_cs);
        setToast(L"Meter updated; steps outside the bar are retained");return true;
    }
    switch(cmd){
    case 3350:configureAudio(WAVE_MAPPER,g_bufferFrames,true);break;
    case 3338:{
        auto src=g_proj.ch[g_sel].sample;
        if(!src||g_importBusy){setToast(L"Select a loaded sample and wait for pending imports");break;}
        if(g_importThread.joinable())g_importThread.join();
        int frames=(int)std::lround(src->rate*60.*g_proj.beats/g_proj.tempo);
        g_importBusy=true;g_importThread=std::thread([src,frames,hwnd,ch=g_sel]{
            try{g_imported=beat::warp(*src,frames);}catch(const std::exception&){g_imported.reset();}
            PostMessageW(hwnd,sampleDone,ch,1);
        });break;
    }
    case 3300:
        if(!loadProjectFromPath(recoveryPath().c_str()))setToast(L"No readable recovery snapshot found");
        break;
    case 3301:case 3302:{
        if(g_exportBusy){setToast(L"An export is running");break;}
        if(cmd==3301 && g_encoder.empty()){
            g_encoder=pickFile(hwnd,false,L"FFmpeg executable\0ffmpeg.exe\0",L"exe",L"Choose your installed ffmpeg.exe for MP3 encoding");
            if(g_encoder.empty())break;
        }
        auto path=pickFile(hwnd,true,cmd==3301?L"MP3 audio\0*.mp3\0":L"Stem folder basename\0*.*\0",cmd==3301?L"mp3":nullptr,cmd==3301?L"Export MP3":L"Enter a new name for the stem folder");
        if(!path.empty())startExport((cmd==3302?path+L"-stems":path).c_str(),g_proj,cmd==3301?1:2);
        break;
    }
    case 3303:performUndo();break;
    case 3304:performRedo();break;
    case 3305:{
        RollCursor cur{0,0,0,g_proj.beats*4*g_proj.pat[g_proj.curPat].bars};
        DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(204),hwnd,pianoEditor,(LPARAM)&cur);break;
    }
    case 3380:{
        GainLane lane{};
        DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(209),hwnd,gainEditor,(LPARAM)&lane);
        break;
    }
    case 3306:DialogBoxW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(203),hwnd,arrangementEditor);break;
    case 3307:importWave(hwnd,pickFile(hwnd,false,L"Wave files\0*.wav\0",L"wav",L"Load sample onto selected track"),g_sel);break;
    case 3308:case 3309:case 3310:case 3311:{
        pushUndo();EnterCriticalSection(&g_cs);auto& ch=g_proj.ch[g_sel];
        if(cmd==3308)ch.sample.reset();
        if(cmd==3309)ch.reverse=!ch.reverse;
        if(cmd==3310)ch.fitBeats=g_proj.beats;
        if(cmd==3311)ch.fitBeats=0;
        LeaveCriticalSection(&g_cs);break;
    }
    case 3312:capture(hwnd);break;
    case 3313:g_midiRecord=!g_midiRecord;setToast(g_midiRecord?L"MIDI step recording armed":L"MIDI step recording off");break;
    case 3316:exportMidiFile(hwnd);break;
    case 3317:case 3318:kitFile(hwnd,cmd==3317);break;
    default:return false;
    }
    return true;
}
