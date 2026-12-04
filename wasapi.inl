#include <mmdeviceapi.h>
#include <audioclient.h>
#include <objbase.h>
#ifdef _MSC_VER
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"uuid.lib")
#endif
static bool g_useWasapi=false;
static HANDLE g_wasapiStop=nullptr,g_wasapiReady=nullptr,g_wasapiThread=nullptr;
static HRESULT g_wasapiResult=E_FAIL;
template<class T> struct AudioInterface {
    T* ptr=nullptr;
    ~AudioInterface(){if(ptr)ptr->Release();}
    T* operator->()const{return ptr;}
};
static HRESULT wasapiLoop() {
    AudioInterface<IMMDeviceEnumerator> devices;AudioInterface<IMMDevice> device;
    AudioInterface<IAudioClient> client;AudioInterface<IAudioRenderClient> render;
    HRESULT h=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),(void**)&devices.ptr);
    if(FAILED(h))return h;
    if(FAILED(h=devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&device.ptr)))return h;
    if(FAILED(h=device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)&client.ptr)))return h;
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,SR,SR*4,4,16,0};
    const DWORD flags=AUDCLNT_STREAMFLAGS_EVENTCALLBACK|AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    if(FAILED(h=client->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,10000000LL*g_bufferFrames*3/SR,0,&fmt,nullptr)))return h;
    struct AudioEvent{HANDLE h=CreateEventW(nullptr,FALSE,FALSE,nullptr);~AudioEvent(){if(h)CloseHandle(h);}} event;
    if(!event.h)return E_FAIL;
    if(FAILED(h=client->SetEventHandle(event.h)))return h;
    if(FAILED(h=client->GetService(__uuidof(IAudioRenderClient),(void**)&render.ptr)))return h;
    UINT32 capacity=0;if(FAILED(h=client->GetBufferSize(&capacity)))return h;
    BYTE* data=nullptr;
    if(FAILED(h=render->GetBuffer(capacity,&data)))return h;
    if(FAILED(h=render->ReleaseBuffer(capacity,AUDCLNT_BUFFERFLAGS_SILENT)))return h;
    if(FAILED(h=client->Start()))return h;
    g_wasapiResult=S_OK;SetEvent(g_wasapiReady);
    HANDLE wait[]={g_wasapiStop,event.h};
    while(WaitForMultipleObjects(2,wait,FALSE,INFINITE)==WAIT_OBJECT_0+1){
        UINT32 padding=0;if(FAILED(h=client->GetCurrentPadding(&padding)))break;
        UINT32 frames=capacity-padding;if(!frames)continue;
        if(FAILED(h=render->GetBuffer(frames,&data)))break;
        fillAudioBuffer((short*)data,(int)frames);
        if(FAILED(h=render->ReleaseBuffer(frames,0)))break;
    }
    client->Stop();return h;
}
static DWORD WINAPI wasapiWorker(void*) {
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_HIGHEST);
    HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HRESULT result=FAILED(init)?init:wasapiLoop();
    if(FAILED(result)){g_wasapiResult=result;SetEvent(g_wasapiReady);}
    if(SUCCEEDED(init))CoUninitialize();
    return 0;
}
static void stopWasapi() {
    if(g_wasapiStop)SetEvent(g_wasapiStop);
    if(g_wasapiThread){WaitForSingleObject(g_wasapiThread,INFINITE);CloseHandle(g_wasapiThread);}
    if(g_wasapiStop)CloseHandle(g_wasapiStop);
    if(g_wasapiReady)CloseHandle(g_wasapiReady);
    g_wasapiThread=g_wasapiStop=g_wasapiReady=nullptr;
}
static bool startWasapi() {
    g_wasapiStop=CreateEventW(nullptr,TRUE,FALSE,nullptr);g_wasapiReady=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!g_wasapiStop||!g_wasapiReady){stopWasapi();return false;}
    g_wasapiResult=E_FAIL;g_wasapiThread=CreateThread(nullptr,0,wasapiWorker,nullptr,0,nullptr);
    if(!g_wasapiThread||WaitForSingleObject(g_wasapiReady,5000)!=WAIT_OBJECT_0||FAILED(g_wasapiResult)){stopWasapi();return false;}
    return true;
}
