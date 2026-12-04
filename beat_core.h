#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace beat {
inline int frames(int tempo,float swing,int step) {
    double unit=44100.0*60/(std::clamp(tempo,40,240)*4);
    double odd=unit*(1+.45*std::clamp(double(swing),0.,.60));
    auto boundary=[&](int n){return std::lround((n/2)*2*unit+(n%2)*odd);};
    return int(boundary(step+1)-boundary(step));
}
inline int snap(int step,int grid,int width) {
    return std::clamp(((step+grid/2)/grid)*grid,0,((width-1)/grid)*grid);
}
inline double drive(double sample,float amount) {
    return amount>0 ? sample*(1+4*amount)/(1+4*amount*std::abs(sample)) : sample;
}
struct Note { signed char pitch; unsigned char velocity, gate; };
struct Step {
    unsigned char velocity,gate;
    Note harmony[3];
};
struct Sample { int rate; std::vector<int16_t> pcm; };
using SamplePtr=std::shared_ptr<const Sample>;
inline unsigned little(const unsigned char* p,int n) {
    unsigned v=0;for(int i=0;i<n;++i)v|=unsigned(p[i])<<(8*i);return v;
}
// Read a bounded RIFF waveform, including padded metadata chunks. Summing
// stereo into a pad voice allows the existing mono voice panner to be reused.
inline SamplePtr readWave(FILE* f) {
    unsigned char h[16];
    if (!f || fread(h,1,12,f)!=12 || memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4)) return {};
    unsigned rate=0,ch=0,bits=0,tag=0,align=0,size=0;
    long start=-1;
    while(fread(h,1,8,f)==8) {
        unsigned n=little(h+4,4);
        if(n>128u*1024*1024) return {};
        long pos=ftell(f);
        if(pos<0 || pos>256*1024*1024) return {};
        if(!memcmp(h,"fmt ",4)) {
            if(n<16||fread(h,1,16,f)!=16) return {};
            tag=little(h,2);ch=little(h+2,2);rate=little(h+4,4);
            align=little(h+12,2);bits=little(h+14,2);
        } else if(!memcmp(h,"data",4)){start=pos;size=n;}
        if(start>=0 && rate)break;
        if(fseek(f,pos+long(n+(n&1)),SEEK_SET))return {};
    }
    if(start<0||rate<8000||rate>192000||(ch!=1&&ch!=2)||
       !((tag==1&&(bits==8||bits==16||bits==24||bits==32))||(tag==3&&bits==32))||
       align!=ch*bits/8||size%align||size/align<2||size/align>rate*30)return {};
    if(fseek(f,start,SEEK_SET))return {};
    auto s=std::make_shared<Sample>();s->rate=rate;s->pcm.resize(size/align);
    for(auto& out:s->pcm){
        if(fread(h,1,align,f)!=align)return {};
        double sum=0;
        for(unsigned c=0;c<ch;++c){
            unsigned v=little(h+c*(bits/8),bits/8);
            if(tag==3){float x;memcpy(&x,&v,4);if(!std::isfinite(x))return {};sum+=std::clamp(x,-1.f,1.f);}
            else if(bits==8)sum+=(double(v)-128)/128;
            else {int64_t signedValue=v;if(v&(1u<<(bits-1)))signedValue-=int64_t(1)<<bits;
                  sum+=double(signedValue)/double(int64_t(1)<<(bits-1));}
        }
        out=int16_t(std::lround(std::clamp(sum/ch,-1.,1.)*32767));
    }
    return s;
}
}
