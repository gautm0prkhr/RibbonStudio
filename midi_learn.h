#pragma once
#include <algorithm>
#include <cmath>

// MIDI channel plus CC, offset by one so zero denotes no binding.
struct MidiBindings {
    static constexpr int tracks=15, perTrack=4, master=tracks*perTrack, slots=master+1;
    unsigned short key[slots]{};
    void bind(int slot,int channel,int cc) {
        const int encoded=1+128*channel+cc;
        for(auto& value:key)if(value==encoded)value=0;
        key[slot]=static_cast<unsigned short>(encoded);
    }
};
struct Pickup {
    int previous=-1, applied=-1;
    bool accept(int value,int target){
        bool close=std::abs(value-target)<=1;
        bool crosses=previous>=0 && (previous-target)*(value-target)<=0;
        bool tracking=applied>=0 && std::abs(target-applied)<=1;
        previous=value;
        if(!(close||crosses||tracking)){applied=-1;return false;}
        applied=value;return true;
    }
};
