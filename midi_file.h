#pragma once
#include <algorithm>
#include <vector>
#include <cstdint>
namespace beat {
struct MidiEvent{int tick,status,note,velocity;};
inline void delta(std::vector<unsigned char>& out,unsigned ticks){
    unsigned char bytes[5];int n=0;
    do{bytes[n++]=ticks&127;ticks>>=7;}while(ticks);
    while(n){--n;out.push_back(bytes[n]|(n?128:0));}
}
inline std::vector<unsigned char> smf(std::vector<MidiEvent> events,int end,int tempo,int beats){
    std::stable_sort(events.begin(),events.end(),[](auto a,auto b){
        if(a.tick!=b.tick)return a.tick<b.tick;
        return (a.status&0xf0)<(b.status&0xf0);
    });
    unsigned us=60000000/tempo;
    std::vector<unsigned char> track={0,255,81,3,(unsigned char)(us>>16),(unsigned char)(us>>8),(unsigned char)us,
                                      0,255,88,4,(unsigned char)beats,2,24,8};
    int last=0;
    for(auto e:events){delta(track,e.tick-last);last=e.tick;track.push_back(e.status);track.push_back(e.note);track.push_back(e.velocity);}
    delta(track,std::max(0,end-last));track.insert(track.end(),{255,47,0});
    std::vector<unsigned char> file={'M','T','h','d',0,0,0,6,0,0,0,1,1,224,'M','T','r','k'};
    for(int shift=24;shift>=0;shift-=8)file.push_back((unsigned char)(track.size()>>shift));
    file.insert(file.end(),track.begin(),track.end());return file;
}
}
