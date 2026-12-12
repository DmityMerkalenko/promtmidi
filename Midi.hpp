#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace pm {
struct Note { int pitch; double start, duration; int velocity; };
struct Melody { int bpm=120, bars=4; std::vector<Note> notes; };
using Bytes=std::vector<uint8_t>;
inline void validate(const Melody& m) {
    if(m.bpm<30 || m.bpm>300 || m.bars<1 || m.bars>32 || m.notes.empty() || m.notes.size()>1024)
        throw std::runtime_error("Invalid tempo, length or note count");
    for(auto n:m.notes) {
        if(n.pitch<0 || n.pitch>127 || n.velocity<1 || n.velocity>127 || !std::isfinite(n.start) || !std::isfinite(n.duration)
           || n.start<0 || n.duration<1.0/480 || n.start+n.duration>m.bars*4+0.00001)
            throw std::runtime_error("Invalid note pitch, timing or velocity");
    }
}
inline void be(Bytes& b, uint32_t v,int n) { for(int i=n-1;i>=0;--i) b.push_back(uint8_t(v>>(i*8))); }
inline void vlq(Bytes& b,uint32_t v) { uint8_t tmp[5]; int n=0; tmp[n++]=uint8_t(v&127); while((v>>=7)) tmp[n++]=uint8_t((v&127)|128); while(n) b.push_back(tmp[--n]); }
inline Bytes encode(const Melody& m) {
    validate(m);
    struct Event { int tick, pitch, velocity; bool on; };
    struct Span { int pitch,start,end,velocity; };
    std::vector<Span> spans;
    for(auto n:m.notes) { int s=int(std::lround(n.start*480)), e=int(std::lround((n.start+n.duration)*480)); spans.push_back({n.pitch,s,std::max(s+1,e),n.velocity}); }
    std::sort(spans.begin(),spans.end(),[](auto a,auto b){return a.pitch!=b.pitch?a.pitch<b.pitch:a.start<b.start;});
    // Merge overlapping equal pitches; avoids premature note-offs on a single MIDI channel.
    std::vector<Span> merged;
    for(auto s:spans) { if(!merged.empty() && merged.back().pitch==s.pitch && merged.back().end>s.start) { merged.back().end=std::max(merged.back().end,s.end); } else merged.push_back(s); }
    std::vector<Event> ev;
    for(auto s:merged) { ev.push_back({s.start,s.pitch,s.velocity,true}); ev.push_back({s.end,s.pitch,0,false}); }
    std::sort(ev.begin(),ev.end(),[](auto a,auto b){ if(a.tick!=b.tick)return a.tick<b.tick; if(a.on!=b.on)return !a.on; return a.pitch<b.pitch; });
    Bytes tr{0,0xff,0x51,3}; be(tr,uint32_t(std::lround(60000000.0/m.bpm)),3);
    tr.insert(tr.end(),{0,0xff,0x58,4,4,2,24,8});
    int prev=0; for(auto e:ev){vlq(tr,uint32_t(e.tick-prev));tr.insert(tr.end(),{uint8_t(e.on?0x90:0x80),uint8_t(e.pitch),uint8_t(e.velocity)});prev=e.tick;}
    vlq(tr,uint32_t(std::max(0,m.bars*4*480-prev)));tr.insert(tr.end(),{0xff,0x2f,0});
    Bytes out{'M','T','h','d'};be(out,6,4);be(out,0,2);be(out,1,2);be(out,480,2);
    out.insert(out.end(),{'M','T','r','k'});be(out,uint32_t(tr.size()),4);out.insert(out.end(),tr.begin(),tr.end());return out;
}
inline Melody demo(){Melody m; m.bpm=140; int pitches[]={69,72,76,74,67,69,65,64,69,72,76,79,77,76,72,69};for(int i=0;i<16;++i)m.notes.push_back({pitches[i],double(i),i%4==3?0.9:0.65,88+i%3*9});return m;}
}
