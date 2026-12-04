// Project v5 extends the original token format. PCM is embedded so moving a
// project or restoring an undo snapshot cannot invalidate a sample path.
static bool writeExtras(FILE* f,const Project& p) {
    fwprintf(f,L"meter %d\n",p.beats);
    for(int slot=0;slot<MidiBindings::slots;++slot)if(p.bindings.key[slot])
        fwprintf(f,L"ccmap %d %u\n",slot,unsigned(p.bindings.key[slot]));
    const wchar_t hex[]=L"0123456789abcdef";
    for(int c=0;c<MAXCH;++c){
        const auto& m=p.ch[c];
        fwprintf(f,L"strip %d %.6f %.6f %.6f %d %d\n",c,m.echoSend,m.spaceSend,m.drive,m.reverse,m.fitBeats);
        if(!m.sample)continue;
        const auto& data=m.sample->pcm;
        fwprintf(f,L"wave %d %d %u\n",c,m.sample->rate,(unsigned)data.size());
        wchar_t buffer[257];
        for(size_t i=0;i<data.size();){
            int used=0;
            while(i<data.size() && used<256){
                unsigned v=(uint16_t)data[i++];
                for(int shift=12;shift>=0;shift-=4)buffer[used++]=hex[(v>>shift)&15];
            }
            buffer[used]=0;
            if(fwprintf(f,L"%ls\n",buffer)<0)return false;
        }
    }
    for(int i=0;i<MAXPAT;++i)for(int c=0;c<MAXCH;++c)for(int s=0;s<32;++s){
        unsigned cut=p.pat[i].tr[c].attenuation[s];
        if(cut)fwprintf(f,L"gainstep %d %d %d %u\n",i,c,s,cut);
        auto& d=p.pat[i].tr[c].detail[s];
        if(d.velocity||d.gate)fwprintf(f,L"touch %d %d %d %u %u\n",i,c,s,(unsigned)d.velocity,(unsigned)d.gate);
        for(auto n:d.harmony)if(n.velocity)fwprintf(f,L"voice %d %d %d %d %u %u\n",i,c,s,(int)n.pitch,(unsigned)n.velocity,(unsigned)n.gate);
    }
    return !ferror(f);
}
static int readExtra(FILE* f,const wchar_t* key,Project& p) {
    int i,c,s,v,g;
    if(!wcscmp(key,L"gainstep")){
        if(fwscanf(f,L"%d %d %d %d",&i,&c,&s,&v)!=4 || i<0 || i>=MAXPAT || c<0 || c>=MAXCH || s<0 || s>=32 || v<0 || v>100)return -1;
        p.pat[i].tr[c].attenuation[s]=static_cast<unsigned char>(v);
        return 1;
    }
    if(!wcscmp(key,L"ccmap")){
        int slot,encoded;
        if(fwscanf(f,L"%d %d",&slot,&encoded)!=2 || slot<0 || slot>=MidiBindings::slots || encoded<1 || encoded>2048)return -1;
        p.bindings.bind(slot,(encoded-1)/128,(encoded-1)%128);return 1;
    }
    if(!wcscmp(key,L"meter")){
        if(fwscanf(f,L"%d",&i)!=1||i<2||i>4)return -1;
        p.beats=i;return 1;
    }
    if(!wcscmp(key,L"strip")){
        float e,r,d;
        if(fwscanf(f,L"%d %f %f %f %d %d",&c,&e,&r,&d,&v,&g)!=6||c<0||c>=MAXCH||
           !(e>=0&&e<=1&&r>=0&&r<=1&&d>=0&&d<=1)||g<0||g>8)return -1;
        auto& m=p.ch[c];m.echoSend=e;m.spaceSend=r;m.drive=d;m.reverse=v!=0;m.fitBeats=g;return 1;
    }
    if(!wcscmp(key,L"wave")){
        int rate,n;
        if(fwscanf(f,L"%d %d %d",&c,&rate,&n)!=3||c<0||c>=MAXCH||rate<8000||rate>192000||n<2||n>30*rate||p.ch[c].sample)return -1;
        auto a=std::make_shared<beat::Sample>();a->rate=rate;a->pcm.reserve(n);
        wchar_t word[257];
        while((int)a->pcm.size()<n){
            if(fwscanf(f,L"%256ls",word)!=1)return -1;
            size_t len=wcslen(word);
            if(len%4||a->pcm.size()+len/4>(size_t)n)return -1;
            unsigned value=0;
            for(size_t j=0;j<len;++j){
                wchar_t h=word[j];int k=h>=L'0'&&h<=L'9'?h-L'0':h>=L'a'&&h<=L'f'?h-L'a'+10:-1;
                if(k<0)return -1;
                value=(value<<4)|k;
                if(j%4==3){a->pcm.push_back((int16_t)value);value=0;}
            }
        }
        p.ch[c].sample=a;return 1;
    }
    bool harmony=!wcscmp(key,L"voice");
    if(harmony || !wcscmp(key,L"touch")){
        int pitch=0;
        if(fwscanf(f,L"%d %d %d",&i,&c,&s)!=3||i<0||i>=MAXPAT||c<0||c>=MAXCH||s<0||s>=32)return -1;
        if(harmony && (fwscanf(f,L"%d",&pitch)!=1||pitch<MIN_OFF||pitch>MAX_OFF))return -1;
        if(fwscanf(f,L"%d %d",&v,&g)!=2||v<0||v>127||g<0||g>32)return -1;
        unsigned cut=p.pat[i].tr[c].attenuation[s];
        if(cut)fwprintf(f,L"gainstep %d %d %d %u\n",i,c,s,cut);
        auto& d=p.pat[i].tr[c].detail[s];
        if(!harmony){d.velocity=(unsigned char)v;d.gate=(unsigned char)g;return 1;}
        for(auto& note:d.harmony)if(!note.velocity && v){
            note={(signed char)pitch,(unsigned char)v,(unsigned char)g};return 1;
        }
        return -1;
    }
    return 0;
}
