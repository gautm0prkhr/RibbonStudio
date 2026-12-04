"""Compile the actual session codec, synth and offline renderer on a host with g++.
Only the Win32 UI/types and wide file opening are substituted in this host test.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess, wave, sys, math, shutil
root=Path(__file__).resolve().parents[1]
src=(root/"ribbon.cpp").read_text()
def part(a,b):
    start=src.index(a)
    return src[start:src.index(b,start)]
harness=r'''
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <memory>
#include <vector>
#include <cassert>
#include <string>
#include <filesystem>
using COLORREF=unsigned;
using ULONGLONG=unsigned long long;
#define RGB(r,g,b) ((r)+((g)<<8)+((b)<<16))
#ifndef _WIN32
static FILE* _wfopen(const wchar_t* p,const wchar_t* m){
    std::wstring mode=m;return fopen(std::filesystem::path(p).string().c_str(),std::string(mode.begin(),mode.end()).c_str());
}
#endif
'''
harness+=part('static const int    SR','static Project              g_proj')
harness+=part('static bool isChannelAudible','static const int NUM_BUFS').replace('#include "hardware_midi.inl"','static void queueMidi(int,int,int,int,ULONGLONG){}')
harness+='\n#include "session_io.inl"\n'+part('static bool readProject','static bool loadProjectFromPath')
harness+=part('static bool serializeProject','static bool writeProject')+part('static bool renderWave','#include "bounce.inl"')
harness+=r'''
int main(){
  Project p{},restored{};loadPreset(p,0);
  assert(p.arrangement.assign(L"ABBA"));p.beats=3;p.songMode=true;
  p.pat[1].bars=2;p.pat[0].tr[KEYS].steps|=1;p.pat[0].tr[KEYS].detail[0]={};
  auto& detail=p.pat[0].tr[KEYS].detail[0];detail.velocity=90;detail.gate=3;detail.harmony[0]={7,72,5};
  auto sample=std::make_shared<beat::Sample>();sample->rate=48000;sample->pcm={-32768,-12,0,1000,32767};
  p.ch[HAT].sample=sample;p.ch[HAT].reverse=true;p.ch[HAT].spaceSend=.8f;p.tempo=120;p.swing=.23f;
  FILE*f=_wfopen(L"song.rib",L"w");assert(f&&serializeProject(f,p)&&!fclose(f));
  assert(readProject(L"song.rib",restored));assert(restored.arrangement.size==4&&restored.arrangement.pattern(2)==1);
  assert(restored.beats==3&&restored.ch[HAT].sample->pcm==sample->pcm&&restored.ch[HAT].reverse);
  assert(restored.pat[0].tr[KEYS].detail[0].harmony[0].velocity==72);
  assert(restored.pat[1].bars==2&&restored.tempo==120&&restored.ch[HAT].spaceSend==.8f);
  p.bindings.bind(12,9,74);
  f=_wfopen(L"mapped.rib",L"w");assert(f && serializeProject(f,p) && !fclose(f));
  Project mapped{};assert(readProject(L"mapped.rib",mapped) && mapped.bindings.key[12]==1227);
  assert(renderWave(L"mix.wav",restored));
  assert(readProject(L"Four-Bar-Signal.rib",restored));
  assert(restored.arrangement.size==4 && restored.arrangement.pattern(3)==4);
  auto& keys=restored.pat[0].tr[KEYS];
  assert(keys.detail[0].gate==8 && keys.detail[0].harmony[1].gate==8);
  assert(restored.pat[4].tr[KEYS].attenuation[15]==100 && keys.attenuation[15]==0);
  auto last=restored.pat[4].tr[KEYS].off[12];
  assert(last!=keys.off[12]);
  f=_wfopen(L"reopen.rib",L"w");assert(f && serializeProject(f,restored) && !fclose(f));
  assert(readProject(L"reopen.rib",mapped) && mapped.pat[4].tr[KEYS].off[12]==last);
  assert(mapped.pat[4].tr[KEYS].attenuation[15]==100);
  assert(renderWave(L"four.wav",mapped));
  assert(readProject(L"First-Light.rib",restored) && restored.arrangement.size==8);
  for(int ver=1;ver<=4;++ver){
    f=fopen("old.rib","w");assert(f);fprintf(f,"RIBBON %d\ntempo 88\n",ver);
    fprintf(f,ver==1?"ch 4 4 .7 0 3":"pat 0 4 3 1");
    for(int i=0;i<(ver<3?16:32);++i)fprintf(f," %d",i);fclose(f);
    assert(readProject(L"old.rib",restored)&&restored.tempo==88&&restored.pat[0].tr[BASS].off[15]==15);
    assert(restored.beats==4&&restored.pat[0].tr[BASS].steps==3&&!restored.ch[HAT].sample);
  }
  f=fopen("bad.rib","w");fprintf(f,"RIBBON 5\nwave 1 44100 4\n0000");fclose(f);
  assert(!readProject(L"bad.rib",restored));
  f=fopen("bad.rib","w");fprintf(f,"RIBBON 5\ntempo 80\n");fclose(f);assert(!readProject(L"bad.rib",restored));
  resetMixDefaults(p);p.ch[KEYS].pan=-1;p.ch[KEYS].echoSend=p.ch[KEYS].spaceSend=0;
  SynthEngine e;e.playNote(p,KEYS,64,100,false,5000);double left=0,right=0;
  for(int i=0;i<8000;++i){double l,r;e.renderFrame(p,l,r,false);left+=l*l;right+=r*r;}
  assert(left>1&&right<1e-12);
}
'''
with TemporaryDirectory() as tmp:
    t=Path(tmp);(t/'session.cpp').write_text(harness)
    for name in ['Four-Bar-Signal.rib','First-Light.rib']:shutil.copyfile(root/'examples'/name,t/name)
    exe=t/('session.exe' if sys.platform=='win32' else 'session')
    subprocess.run(['g++','-std=c++17','-O2','-I',str(root),str(t/'session.cpp'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],cwd=t,check=True)
    with wave.open(str(t/'mix.wav')) as w:
        assert (w.getnchannels(),w.getframerate(),w.getsampwidth())==(2,44100,2)
        assert abs(w.getnframes()/44100-(6*3*.5+2))<.002
    with wave.open(str(t/'four.wav')) as w:
        assert w.getnframes()==44100*10
        assert any(w.readframes(44100))
print("PASS legacy v1-v5 import, v6 session recall, chord gates, independent ending, automation, four-bar bounce and mix pan")
