// Session master insert. The UI owns component setup and swaps instances between blocks.
struct MasterComApartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ~MasterComApartment(){if(SUCCEEDED(result))CoUninitialize();}
};
struct MasterInsert {
    plugin_render::Instance instance;
    float input[2][256]{},output[2][256]{};
    float* inputPlanes[2]={input[0],input[1]};
    float* outputPlanes[2]={output[0],output[1]};
    Steinberg_Vst_AudioBusBuffers inputBus{},outputBus{};
    Steinberg_Vst_ProcessContext context{};
    Steinberg_Vst_ProcessData block{};
    int latency=0,tail=0;

    bool open(const fs::path& path){
        if(plugin_render::openFirstClass(instance,path))return false;
        auto* c=instance.component;
        auto* p=instance.processor;
        if(c->lpVtbl->getBusCount(c,0,0)!=1 || c->lpVtbl->getBusCount(c,0,1)!=1)return false;
        if(p->lpVtbl->canProcessSampleSize(p,0)!=0)return false;
        for(int dir=0;dir<=1;++dir){
            Steinberg_Vst_BusInfo info{};
            if(c->lpVtbl->getBusInfo(c,0,dir,0,&info)!=0 || info.channelCount!=2)return false;
            auto result=c->lpVtbl->activateBus(c,0,dir,0,1);
            if(result && result!=Steinberg_kNotImplemented)return false;
        }
        Steinberg_Vst_ProcessSetup setup{Steinberg_Vst_ProcessModes_kRealtime,0,256,44100.};
        if(p->lpVtbl->setupProcessing(p,&setup) || c->lpVtbl->setActive(c,1))return false;
        instance.active=true;
        auto result=p->lpVtbl->setProcessing(p,1);
        if(result && result!=Steinberg_kNotImplemented)return false;
        instance.processing=result==0;
        auto delay=p->lpVtbl->getLatencySamples(p);
        if(delay>44100u*5)return false;
        latency=(int)delay;
        tail=(int)std::min<Steinberg_uint32>(2*44100,p->lpVtbl->getTailSamples(p));
        inputBus.numChannels=outputBus.numChannels=2;
        inputBus.Steinberg_Vst_AudioBusBuffers_channelBuffers32=inputPlanes;
        outputBus.Steinberg_Vst_AudioBusBuffers_channelBuffers32=outputPlanes;
        block.processMode=setup.processMode;block.numInputs=block.numOutputs=1;
        block.inputs=&inputBus;block.outputs=&outputBus;block.processContext=&context;
        context.sampleRate=44100;return true;
    }
    bool process(short* stereo,int frames,int tempo,bool playing){
        for(int n=0;n<frames;++n)for(int ch=0;ch<2;++ch){
            input[ch][n]=stereo[n*2+ch]/32768.f;output[ch][n]=0;
        }
        context.state=Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid;
        if(playing)context.state|=Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying;
        context.tempo=tempo;block.numSamples=frames;outputBus.silenceFlags=0;
        if(instance.processor->lpVtbl->process(instance.processor,&block))return false;
        for(int ch=0;ch<2;++ch)for(int n=0;n<frames;++n)if(!std::isfinite(output[ch][n]))return false;
        for(int n=0;n<frames;++n)for(int ch=0;ch<2;++ch)
            stereo[2*n+ch]=(short)std::lround(std::clamp(output[ch][n]*32768.f,-32768.f,32767.f));
        context.projectTimeSamples+=frames;
        return true;
    }
};
static std::unique_ptr<MasterInsert> masterInsert;
static fs::path masterModule;
static bool masterFailed=false,masterBypassed=false;
static constexpr UINT masterError=WM_APP+92;

// Input is always the stereo PCM produced by renderWave. A distinct instance
// processes the export so seeking or playing the transport cannot change it.
static bool printMasterInsert(const fs::path& module,const fs::path& dry,const fs::path& target,int tempo){
    MasterComApartment com;
    MasterInsert fx;
    if(!fx.open(module))return false;
    using Stream=std::unique_ptr<FILE,decltype(&fclose)>;
    Stream src(_wfopen(dry.c_str(),L"rb"),fclose);
    Stream out(_wfopen(target.c_str(),L"wb"),fclose);
    unsigned char header[44]{};
    if(!src || !out || fread(header,1,sizeof(header),src.get())!=44 || memcmp(header,"RIFF",4) || memcmp(header+36,"data",4))return false;
    uint32_t bytes;memcpy(&bytes,header+40,4);
    int frames=(int)(bytes/4),total=frames+fx.tail;
    uint32_t outBytes=total*4, riffBytes=outBytes+36;
    memcpy(header+4,&riffBytes,4);memcpy(header+40,&outBytes,4);
    if(fwrite(header,1,44,out.get())!=44)return false;
    for(int pos=0;pos<total+fx.latency;){
        short samples[512]{};
        int count=std::min(256,total+fx.latency-pos);
        int read=std::clamp(frames-pos,0,count);
        if(read && fread(samples,4,read,src.get())!=(size_t)read)return false;
        if(!fx.process(samples,count,tempo,true))return false;
        int skip=std::clamp(fx.latency-pos,0,count);
        if(fwrite(samples+2*skip,4,count-skip,out.get())!=(size_t)(count-skip))return false;
        pos+=count;
    }
    return fclose(out.release())==0;
}
