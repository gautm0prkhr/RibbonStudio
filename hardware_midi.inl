// One producer (the render worker) and one consumer (the MIDI worker).
// The audio thread never waits for a hardware MIDI driver.
struct HardwareNote { int channel,key,velocity; ULONGLONG time,off; };
static std::array<HardwareNote,2048> midiQueue{};
static std::atomic<unsigned> midiWrite{0},midiRead{0};
static std::atomic<bool> midiRunning{false},midiPanic{false};
static std::thread midiWorker;
static HMIDIOUT g_midiOut{};
static int percussionKey(int kind){
    static const int drum[MAXCH]={36,38,42,39,0,0,0,0,46,44,47,35};
    return drum[kind];
}
static void queueMidi(int kind,int midi,int velocity,int gate,ULONGLONG when){
    if(!midiRunning)return;
    unsigned w=midiWrite.load(std::memory_order_relaxed);
    if(w-midiRead.load(std::memory_order_acquire)>=midiQueue.size())return;
    int ch=isDrum(kind)?9:(kind>=9?kind+1:kind);
    midiQueue[w%midiQueue.size()]={ch,isDrum(kind)?percussionKey(kind):midi,std::clamp(velocity,1,127),
                                  when,when+std::max(1,gate)*1000ULL/SR};
    midiWrite.store(w+1,std::memory_order_release);
}
static void sendHardwareNotes(){
    ULONGLONG releases[16][128]{};
    while(midiRunning){
        if(midiPanic.exchange(false)){midiOutReset(g_midiOut);memset(releases,0,sizeof(releases));midiRead=midiWrite.load();}
        auto now=GetTickCount64();
        for(int ch=0;ch<16;++ch)for(int k=0;k<128;++k)if(releases[ch][k]&&releases[ch][k]<=now){
            midiOutShortMsg(g_midiOut,0x80|ch|(k<<8));releases[ch][k]=0;
        }
        unsigned r=midiRead.load();
        while(r!=midiWrite.load(std::memory_order_acquire)){
            auto n=midiQueue[r%midiQueue.size()];if(n.time>now)break;
            if(releases[n.channel][n.key])midiOutShortMsg(g_midiOut,0x80|n.channel|(n.key<<8));
            midiOutShortMsg(g_midiOut,0x90|n.channel|(n.key<<8)|(n.velocity<<16));
            releases[n.channel][n.key]=n.off;++r;midiRead.store(r,std::memory_order_release);
        }
        Sleep(1);
    }
}
static void stopHardwareMidi(){
    midiRunning=false;
    if(midiWorker.joinable())midiWorker.join();
    if(g_midiOut){midiOutReset(g_midiOut);midiOutClose(g_midiOut);g_midiOut=nullptr;}
    midiRead=midiWrite.load();
}
