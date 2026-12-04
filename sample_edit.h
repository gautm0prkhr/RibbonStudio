#pragma once
#include "beat_core.h"

namespace beat {
inline SamplePtr editRegion(const Sample& source, int first, int end, int fadeInMs, int fadeOutMs, bool normalize) {
    if (first < 0 || end > int(source.pcm.size()) || end-first < 2 || fadeInMs < 0 || fadeOutMs < 0) return {};
    auto out = std::make_shared<Sample>();
    out->rate = source.rate;
    out->pcm.assign(source.pcm.begin()+first, source.pcm.begin()+end);
    int peak = 0;
    for (int16_t v : out->pcm) peak = std::max(peak, std::abs(int(v)));
    const double gain = normalize && peak ? 32767.0/peak : 1.0;
    int length = end-first;
    const int attack = std::min(length, int(std::lround(source.rate*fadeInMs/1000.0)));
    const int release = std::min(length, int(std::lround(source.rate*fadeOutMs/1000.0)));
    for (int i=0; i<length; ++i) {
        double level = gain;
        if (i < attack) level *= double(i)/std::max(1,attack-1);
        if (length-1-i < release) level *= double(length-1-i)/std::max(1,release-1);
        out->pcm[i] = int16_t(std::lround(out->pcm[i]*level));
    }
    return out;
}
inline bool writeMonoWave(FILE* out, const Sample& sample) {
    if (!out) return false;
    uint32_t bytes=uint32_t(sample.pcm.size()*2), riff=36+bytes, fmt=16, rate=sample.rate, speed=rate*2;
    uint16_t pcm=1, channels=1, align=2, bits=16;
    auto put=[&](const void* ptr,size_t len){return fwrite(ptr,1,len,out)==len;};
    return put("RIFF",4)&&put(&riff,4)&&put("WAVEfmt ",8)&&put(&fmt,4)&&put(&pcm,2)&&put(&channels,2)
        &&put(&rate,4)&&put(&speed,4)&&put(&align,2)&&put(&bits,2)&&put("data",4)&&put(&bytes,4)
        &&put(sample.pcm.data(),bytes);
}
}
