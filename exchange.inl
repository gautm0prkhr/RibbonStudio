#include "midi_file.h"
static void exportMidiFile(HWND hwnd) {
    auto path=pickFile(hwnd,true,L"Standard MIDI file\0*.mid\0",L"mid",L"Export notes and song timing");
    if(path.empty())return;
    const Project& p=g_proj;std::vector<beat::MidiEvent> events;
    int cursor=0;
    static const int drums[MAXCH]={36,38,42,39,0,0,0,0,46,44,47,35};
    for(int i=0;i<(p.songMode?p.arrangement.size:1);++i){
        int index=p.songMode?p.arrangement.pattern(i):p.curPat;auto& pat=p.pat[index];
        for(int s=0;s<p.beats*4*pat.bars;++s,cursor+=120){
            int start=cursor+(s%2?(int)std::lround(p.swing*.45*120):0);
            for(int c=0;c<MAXCH;++c){
                auto& row=pat.tr[c];if(!(row.steps&(1u<<s))||!isChannelAudible(p,c))continue;
                auto add=[&](int off,int v,int gate){
                    int chan=isDrum(c)?9:(c>=9?c+1:c),note=isDrum(c)?drums[c]:channelRootMidi(c)+off;
                    events.push_back({start,0x90|chan,note,v});events.push_back({start+std::max(1,gate)*120-1,0x80|chan,note,0});
                };
                auto& d=row.detail[s];add(row.off[s],d.velocity?d.velocity:((row.accents&(1u<<s))?120:100),d.gate);
                for(auto n:d.harmony)if(n.velocity)add(n.pitch,n.velocity,n.gate);
            }
        }
    }
    auto bytes=beat::smf(std::move(events),cursor,p.tempo,p.beats);
    std::wstring tmp=path+L".tmp."+std::to_wstring(GetCurrentProcessId());
    FILE* f=_wfopen(tmp.c_str(),L"wb");bool ok=false;
    if(f){ok=fwrite(bytes.data(),1,bytes.size(),f)==bytes.size();if(fclose(f))ok=false;}
    if(ok)ok=MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING)!=0;
    if(!ok)DeleteFileW(tmp.c_str());
    setToast(ok?L"MIDI file exported":L"MIDI export failed");
}
static void kitFile(HWND hwnd,bool save) {
    auto file=pickFile(hwnd,save,L"Ribbon kit\0*.ribkit\0",L"ribkit",save?L"Save current sounds as a kit":L"Apply kit to current song");
    if(file.empty())return;
    if(save){
        Project kit=g_proj;
        for(auto& pat:kit.pat)pat={};
        for(auto& pat:kit.pat)pat.bars=1;
        setToast(writeProject(file.c_str(),kit)?L"Kit saved":L"Could not save kit");return;
    }
    Project kit{};
    if(!readProject(file.c_str(),kit)){setToast(L"Could not read kit");return;}
    pushUndo();EnterCriticalSection(&g_cs);
    for(int c=0;c<MAXCH;++c){
        auto& dst=g_proj.ch[c];auto& src=kit.ch[c];
        dst.sample=src.sample;dst.fitBeats=src.fitBeats;dst.reverse=src.reverse;
        dst.tone=src.tone;dst.decay=src.decay;dst.drive=src.drive;
    }
    g_proj.soundPack=kit.soundPack;LeaveCriticalSection(&g_cs);setToast(L"Kit applied");
}
