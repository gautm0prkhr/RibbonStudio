// Runs only in a child process. The workstation exchanges short WAV files with it.
#include "vendor/vst3/vst3_c_api.h"
#include "sample_edit.h"
namespace plugin_render {
using Result = Steinberg_tresult;
using Count = Steinberg_uint32;
using Event = Steinberg_Vst_Event;
static Count __stdcall immortal(void*) { return 1; }
static Result __stdcall hostQuery(void* self,const Steinberg_TUID id,void** out) {
    *out=nullptr;
    if (memcmp(id,Steinberg_FUnknown_iid,16) && memcmp(id,Steinberg_Vst_IHostApplication_iid,16)) return Steinberg_kNoInterface;
    *out=self; return 0;
}
static Result __stdcall hostName(void*,Steinberg_Vst_String128 name) {
    const char16_t text[]=u"Ribbon Studio";
    memcpy(name,text,sizeof(text)); return 0;
}
static Result __stdcall noObject(void*,Steinberg_TUID,Steinberg_TUID,void** out) {
    *out=nullptr; return Steinberg_kNoInterface;
}
static Steinberg_Vst_IHostApplicationVtbl hostTable{hostQuery,immortal,immortal,hostName,noObject};
static Steinberg_Vst_IHostApplication host{&hostTable};

struct NoteBlock { Steinberg_Vst_IEventList api; int size=0; Event note{}; };
static Result __stdcall eventQuery(void* self,const Steinberg_TUID id,void** out) {
    *out=nullptr;
    if (memcmp(id,Steinberg_FUnknown_iid,16) && memcmp(id,Steinberg_Vst_IEventList_iid,16)) return Steinberg_kNoInterface;
    *out=self; return 0;
}
static Steinberg_int32 __stdcall countEvents(void* self) {return static_cast<NoteBlock*>(self)->size;}
static Result __stdcall getEvent(void* self,Steinberg_int32 index,Event* event) {
    auto* block=static_cast<NoteBlock*>(self);
    if(index!=0 || !block->size) return Steinberg_kResultFalse;
    *event=block->note;return 0;
}
static Result __stdcall rejectEvent(void*,Event*) {return Steinberg_kNotImplemented;}
static Steinberg_Vst_IEventListVtbl eventTable{eventQuery,immortal,immortal,countEvents,getEvent,rejectEvent};

struct Instance {
    HMODULE module{};
    bool entered=false, initialized=false, active=false, processing=false;
    Steinberg_IPluginFactory* factory{};
    Steinberg_Vst_IComponent* component{};
    Steinberg_Vst_IAudioProcessor* processor{};
    ~Instance() {
        if(processing)processor->lpVtbl->setProcessing(processor,0);
        if(active)component->lpVtbl->setActive(component,0);
        if(processor)processor->lpVtbl->release(processor);
        if(initialized)component->lpVtbl->terminate(component);
        if(component)component->lpVtbl->release(component);
        if(factory)factory->lpVtbl->release(factory);
        if(module) {
            auto leave=reinterpret_cast<bool(*)()>(GetProcAddress(module,"ExitDll"));
            if(entered && leave)leave();
            FreeLibrary(module);
        }
    }
};
static fs::path binary(fs::path path) {
    if (!fs::is_directory(path)) return path;
    auto folder=path/L"Contents"/L"x86_64-win";
    auto same=folder/path.filename();
    if(fs::is_regular_file(same))return same;
    if(fs::is_directory(folder))for(const auto& entry:fs::directory_iterator(folder))
        if(entry.is_regular_file() && entry.path().extension()==L".vst3")return entry.path();
    return {};
}
static int openFirstClass(Instance& instance,const fs::path& module) {
    auto dll=binary(module);
    if(dll.empty())return 3;
    instance.module=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!instance.module)return 3;
    auto init=reinterpret_cast<bool(*)()>(GetProcAddress(instance.module,"InitDll"));
    if(init && !init())return 3;
    instance.entered=true;
    auto getFactory=reinterpret_cast<Steinberg_IPluginFactory*(*)()>(GetProcAddress(instance.module,"GetPluginFactory"));
    if(!getFactory || !(instance.factory=getFactory()))return 3;
    auto* factory=instance.factory;
    for(int i=0;i<factory->lpVtbl->countClasses(factory);++i){
        Steinberg_PClassInfo info{};
        if(factory->lpVtbl->getClassInfo(factory,i,&info)!=0 || strncmp(info.category,"Audio Module Class",32))continue;
        if(factory->lpVtbl->createInstance(factory,info.cid,Steinberg_Vst_IComponent_iid,(void**)&instance.component)==0 && instance.component)break;
    }
    auto* component=instance.component;
    if(!component || component->lpVtbl->initialize(component,reinterpret_cast<Steinberg_FUnknown*>(&host)))return 4;
    instance.initialized=true;
    if(component->lpVtbl->queryInterface(component,Steinberg_Vst_IAudioProcessor_iid,(void**)&instance.processor))return 4;
    auto* processor=instance.processor;
    return 0;
}
static int render(const fs::path& module,const fs::path& input,const fs::path& output,int pitch,int tempo,bool synth) {
    beat::SamplePtr source;
    if(!synth){
        FILE* file=_wfopen(input.c_str(),L"rb");
        source=beat::readWave(file); if(file)fclose(file);
        if(!source)return 2;
    }
    const int rate=source?source->rate:44100;
    Instance instance;
    int opened=openFirstClass(instance,module);
    if(opened)return opened;
    auto* component=instance.component;
    auto* processor=instance.processor;
    const int inputs=component->lpVtbl->getBusCount(component,0,0), outputs=component->lpVtbl->getBusCount(component,0,1);
    if(inputs<0 || inputs>32 || outputs<1 || outputs>32 || (!synth && !inputs))return 5;
    if(synth && component->lpVtbl->getBusCount(component,1,0)<1)return 5;
    if(processor->lpVtbl->canProcessSampleSize(processor,0)!=0)return 5;
    std::vector<Steinberg_Vst_AudioBusBuffers> ins(inputs),outs(outputs);
    struct Buffer { float data[2][256]{};float* ptr[2]={data[0],data[1]}; };
    Buffer in,out;
    for(int dir=0;dir<2;++dir) {
        auto& buses=dir?outs:ins;
        for(int b=0;b<int(buses.size());++b) {
            if (b==0) {
                Steinberg_Vst_BusInfo info{};
                if(component->lpVtbl->getBusInfo(component,0,dir,b,&info) || info.channelCount<1 || info.channelCount>2)return 5;
                buses[b].numChannels=info.channelCount;
                buses[b].Steinberg_Vst_AudioBusBuffers_channelBuffers32=dir?out.ptr:in.ptr;
            }
            auto status=component->lpVtbl->activateBus(component,0,dir,b,b==0);
            if(b==0 && status!=0 && status!=Steinberg_kNotImplemented)return 5;
        }
    }
    if(synth)component->lpVtbl->activateBus(component,1,0,0,1);
    Steinberg_Vst_ProcessSetup setup{Steinberg_Vst_ProcessModes_kOffline,0,256,double(rate)};
    if(processor->lpVtbl->setupProcessing(processor,&setup)){
        setup.processMode=Steinberg_Vst_ProcessModes_kRealtime;
        if(processor->lpVtbl->setupProcessing(processor,&setup))return 5;
    }
    if(component->lpVtbl->setActive(component,1))return 5;
    instance.active=true;
    Result start=processor->lpVtbl->setProcessing(processor,1);
    if(start!=0 && start!=Steinberg_kNotImplemented)return 5;
    instance.processing=(start==0);
    const int latency=int(std::min<Count>(processor->lpVtbl->getLatencySamples(processor),rate*5));
    int tail=int(std::min<Count>(processor->lpVtbl->getTailSamples(processor),rate*2));
    const int length=synth?rate*2:std::min(rate*30,int(source->pcm.size())+tail);
    beat::Sample result{rate,std::vector<int16_t>(length)};
    NoteBlock events{{&eventTable}};
    Steinberg_Vst_ProcessContext context{};
    context.state=Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying|Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid|Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid;
    context.sampleRate=rate;context.tempo=tempo;
    Steinberg_Vst_ProcessData block{};
    block.processMode=setup.processMode;block.numInputs=inputs;block.numOutputs=outputs;
    block.inputs=ins.data();block.outputs=outs.data();block.processContext=&context;
    if(synth)block.inputEvents=&events.api;
    for(int pos=0;pos<length+latency;pos+=256) {
        block.numSamples=std::min(256,length+latency-pos);
        context.projectTimeSamples=pos;context.projectTimeMusic=double(pos)*tempo/(60.*rate);
        for(auto& bus:outs)bus.silenceFlags=0;
        for(int j=0;j<block.numSamples;++j){
            float value=source && pos+j<int(source->pcm.size())?source->pcm[pos+j]/32768.f:0.f;
            in.data[0][j]=in.data[1][j]=value;
            out.data[0][j]=out.data[1][j]=0;
        }
        events.size=0;
        if(synth && (pos==0 || (pos<=rate && rate<pos+block.numSamples))){
            events.size=1;events.note={};events.note.type=pos==0?0:1;
            if(!pos) events.note.Steinberg_Vst_Event_noteOn={0,(short)pitch,0,.8f,rate,1};
            else {events.note.sampleOffset=rate-pos;events.note.Steinberg_Vst_Event_noteOff={0,(short)pitch,0,1,0};}
        }
        if(processor->lpVtbl->process(processor,&block))return 6;
        for(int j=0;j<block.numSamples;++j){
            int n=pos+j-latency;if(n<0)continue;
            double v=out.data[0][j];
            if(outs[0].numChannels==2)v=(v+out.data[1][j])*.5;
            if(!std::isfinite(v))return 6;
            result.pcm[n]=int16_t(std::lround(std::clamp(v,-1.,1.)*32767));
        }
    }
    FILE* file=_wfopen(output.c_str(),L"wb");if(!file)return 7;
    bool ok=beat::writeMonoWave(file,result);return fclose(file)==0 && ok?0:7;
}
}
