#include "../sample_edit.h"
#include "../midi_learn.h"
// Compile directly with a C++17 compiler. No Windows SDK required.
#include "../beat_core.h"
#include "../arrangement.h"
#include "../midi_file.h"
#include "../warp.h"
#include <cassert>
#include <iostream>

int main(){
    for(int tempo=40;tempo<=240;++tempo)for(float swing:{0.f,.17f,.6f}){
        int song=0;for(int s=0;s<32;++s)song+=beat::frames(tempo,swing,s);
        assert(std::abs(song-44100.*60*8/tempo)<=1);
        assert(beat::frames(tempo,swing,0)>=beat::frames(tempo,swing,1)-1);
    }
    for(int width:{8,12,16,24,32})for(int grid:{1,2,4})for(int i=0;i<width;++i){
        int q=beat::snap(i,grid,width);assert(q>=0&&q<width&&q%grid==0);
        assert(beat::snap(q,grid,width)==q);
    }
    for(double x:{-1.,-.3,0.,.3,1.}){
        assert(beat::drive(x,0)==x);
        assert(std::abs(beat::drive(x,1)+beat::drive(-x,1))<1e-8);
        assert(std::abs(beat::drive(x,1))<=1);
    }
    Arrangement order;
    assert(order.assign(L"A, b B D"));assert(order.pattern(5)==1);
    assert(!order.assign(L"A?"));assert(!order.assign(L""));assert(order.size==4);
    std::vector<unsigned char> vlq;beat::delta(vlq,16384);
    assert((vlq==std::vector<unsigned char>{129,128,0}));
    auto midi=beat::smf({{0,144,60,100},{480,128,60,0}},480,120,3);
    assert(!memcmp(midi.data(),"MThd",4)&&midi[12]==1&&midi[13]==224&&midi.back()==0);
    unsigned size=0;for(int j=18;j<22;++j)size=(size<<8)|midi[j];assert(size==midi.size()-22);
    beat::Sample tone{44100,{}};
    for(int i=0;i<22050;++i)tone.pcm.push_back((int16_t)(20000*std::sin(i*440.*6.28318530718/44100)));
    auto warped=beat::warp(tone,33075);assert(warped&&warped->pcm.size()==33075);
    int crossings=0;for(int i=1;i<33075;++i)if(warped->pcm[i-1]<0&&warped->pcm[i]>=0)++crossings;
    assert(std::abs(crossings/.75-440)<8);assert(!beat::warp(tone,12));
    FILE* wav=tmpfile();assert(wav);
    const unsigned char data[]={'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x44,0xac,0,0,0x88,0x58,1,0,2,0,16,0,'d','a','t','a',4,0,0,0,0,0,255,127};
    fwrite(data,1,sizeof(data),wav);rewind(wav);auto sample=beat::readWave(wav);
    assert(sample&&sample->rate==44100&&sample->pcm.size()==2&&sample->pcm.back()>32760);
    fclose(wav);wav=tmpfile();fwrite(data,1,sizeof(data)-1,wav);rewind(wav);assert(!beat::readWave(wav));fclose(wav);
    beat::Sample ramp{1000,{500,1000,2000,4000,4000,2000,1000}};
    auto edited=beat::editRegion(ramp,1,6,2,2,true);
    assert(edited && edited->pcm.size()==5 && edited->pcm.front()==0 && edited->pcm.back()==0);
    assert(edited->pcm[2]==32767 && ramp.pcm[3]==4000);
    assert(!beat::editRegion(ramp,5,9,0,0,false));
    MidiBindings mappings;
    mappings.bind(1,0,7);mappings.bind(2,0,7);assert(!mappings.key[1] && mappings.key[2]==8);
    Pickup pickup;assert(!pickup.accept(0,60));assert(!pickup.accept(45,60));
    assert(pickup.accept(70,60));assert(pickup.accept(35,70));assert(!pickup.accept(36,100));
    std::cout<<"PASS timing, swing, quantization, drive, arrangement, MIDI, warp and WAV import\n";
}
