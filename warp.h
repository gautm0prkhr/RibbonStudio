#pragma once
#include "beat_core.h"
namespace beat {
// Overlap-add with a local waveform-similarity search. Analysis advances
// independently of synthesis, so the pitch within each grain stays intact.
inline SamplePtr warp(const Sample& input,int frames) {
    int n=(int)input.pcm.size(),hop=std::max(32,input.rate/100);
    if(n<4*hop||frames<4*hop||frames>30*input.rate||frames<n/4||frames>4*n)return {};
    auto out=std::make_shared<Sample>();out->rate=input.rate;out->pcm.resize(frames);
    std::copy_n(input.pcm.begin(),2*hop,out->pcm.begin());
    for(int dst=hop;dst<frames;dst+=hop){
        int expected=(int)((int64_t)dst*(n-2*hop)/(frames-hop));
        int low=std::max(0,expected-hop/2),high=std::min(n-2*hop,expected+hop/2);
        int overlap=std::min(hop,frames-dst),best=std::clamp(expected,low,high);
        double score=-2;
        for(int src=low;src<=high;src+=4){
            double dot=0,x2=1,y2=1;
            for(int j=0;j<overlap;j+=8){
                double x=input.pcm[src+j],y=out->pcm[dst+j];dot+=x*y;x2+=x*x;y2+=y*y;
            }
            double match=dot/std::sqrt(x2*y2);
            if(match>score){score=match;best=src;}
        }
        for(int j=0;j<overlap;++j){
            double t=(j+.5)/hop;
            out->pcm[dst+j]=(int16_t)std::lround((1-t)*out->pcm[dst+j]+t*input.pcm[best+j]);
        }
        int tail=std::min(hop,frames-dst-hop);
        if(tail>0)std::copy_n(input.pcm.begin()+best+hop,tail,out->pcm.begin()+dst+hop);
    }
    return out;
}
}
