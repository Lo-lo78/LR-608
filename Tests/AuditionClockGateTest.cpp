// SPDX-License-Identifier: AGPL-3.0-or-later
// Compare the previous always-scanned sample clock with the gated path.
#include "DrumTimingEngine.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <tuple>
#include <vector>
#include <algorithm>
#include <cassert>
using namespace lr608;
using Event=std::tuple<int,int,int,int,int,int>;
struct Result { std::vector<Event> events; std::uint64_t scans=0; };
Result run(bool gated, bool withMidi)
{
    std::array<DrumTimingEngine,128> engines;
    TimingSettings settings;settings.sampleRate=48000;settings.tempo=120;
    for(int slot=0;slot<128;++slot){settings.rollDivision=slot==0?5:slot==1?7:0;engines[slot].setSettings(settings);engines[slot].reset();}
    Result out;
    auto any=[&]{for(const auto& e:engines){++out.scans;if(e.needsSampleClock())return true;}return false;};
    bool active=false;
    for(int sample=0;sample<16000;++sample)
    {
        if(sample%128==0)active=any(); // recomputed after the block's settings
        bool received=false;
        auto hit=[&](int slot,DrumTrigger h){out.events.emplace_back(sample,slot,0,h.note,h.velocity,0);};
        auto midi=[&](int slot,GeneratedDrumMidi h){out.events.emplace_back(sample,slot,h.noteOn?1:2,h.note,h.velocity,h.channel);};
        auto feed=[&](int slot,int status,int d1,int d2){received=true;engines[slot].handleMidi(std::uint8_t(status),std::uint8_t(d1),std::uint8_t(d2),[&](auto h){hit(slot,h);},[&](auto h){midi(slot,h);});};
        // Audition is a direct one-shot and must not arm a timing clock.
        if(sample==0||sample==8000)hit(3,{36,115});
        if(withMidi){
            if(sample==7)feed(0,0x92,36,100);
            if(sample==131)feed(1,0x90,38,95);
            if(sample==1500)feed(0,0xe2,0,96);
            if(sample==3500)feed(0,0x82,36,0);
            if(sample==4801)feed(1,0x80,38,0);
            if(sample==6100)feed(2,0xb0,1,127);
            if(sample==6101)feed(2,0x90,38,110);
            if(sample==7100)feed(2,0x80,38,0);
            if(sample==9201)feed(0,0x92,36,80);
            if(sample==12200)feed(0,0x82,36,0);
        }
        if(gated&&received)active=any();
        if(!gated||active){
            active=false;
            for(int slot=0;slot<128;++slot){auto& e=engines[slot];++out.scans;if(!e.needsSampleClock())continue;e.tick([&](auto h){hit(slot,h);},[&](auto h){midi(slot,h);});if(gated)active|=e.needsSampleClock();}
        }
    }
    return out;
}
int main()
{
    for(bool withMidi:{false,true}){
        auto before=run(false,withMidi),after=run(true,withMidi);
        if(before.events!=after.events){std::cerr<<"Sample timing or generated MIDI changed\n";return 1;}
        if(after.scans>=before.scans){std::cerr<<"Clock gate did not reduce scans\n";return 2;}
        std::cout<<(withMidi?"MIDI, Roll, Drag and Audition":"Audition only")<<": identical "<<before.events.size()<<" events; scheduler checks "<<before.scans<<" -> "<<after.scans<<'\n';
    }
}
