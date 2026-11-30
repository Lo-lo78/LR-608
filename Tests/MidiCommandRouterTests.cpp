// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/MidiCommandRouter.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
using namespace lr608::midiCommands;
int main()
{
    const unsigned char note[] {0x9f,60,100}, off[] {0x8f,60,40}, zero[] {0x9f,60,0};
    const unsigned char wheel[] {0xe2,1,64}, ccBytes[] {0xb0,74,127}, pc[] {0xc0,10}, at[] {0xd0,30}, poly[] {0xa0,60,42}, sys[] {0xf8};
    assert(decode(note,3).kind == noteOn && decode(note,3).channel == 15);
    assert(decode(off,3).kind == noteOff && decode(zero,3).kind == noteOff);
    assert(decode(wheel,3).value == 8193 && decode(wheel,3).kind == bend);
    assert(decode(ccBytes,3).kind == cc && decode(pc,2).kind == program);
    assert(decode(at,2).kind == pressure && decode(poly,3).kind == polyPressure && decode(sys,1).kind == none);
    assert(!valid({cc,0,123,trigger,true}));
    assert(conflicts({cc,0,74,trigger,false},{cc,0,74,increment,false}));
    assert(!conflicts({cc,0,74,increment,false},{cc,0,74,decrement,false}));
    Router<5> r;
    std::array<Binding,5> b {{{noteOn,15,60,trigger,true},{cc,0,74,trigger,false},{cc,0,74,release,false},{noteOff,15,61,trigger,true},{noteOn,15,60,trigger,false}}};
    r.configure(b,{1,1,1,1,2}); r.setMode(1);
    Action a;
    assert(r.process(decode(note,3))); assert(r.pop(a) && a.row == 0 && a.token == r.token());
    r.setMode(0); assert(r.process(decode(off,3))); assert(!r.pop(a));
    assert(!r.process(decode(note,3))); r.setMode(1);
    assert(!r.process(decode(note,3))); assert(r.pop(a) && a.row == 0);
    assert(!r.process(decode(off,3))); assert(!r.process(decode(off,3)));
    assert(!r.process({cc,0,74,20})); assert(!r.pop(a));
    assert(!r.process({cc,0,74,70})); assert(r.pop(a) && a.row == 1);
    assert(!r.process({cc,0,74,80})); assert(!r.pop(a));
    assert(!r.process({cc,0,74,10})); assert(r.pop(a) && a.row == 2);
    assert(r.process({noteOn,15,61,100})); assert(!r.pop(a));
    assert(r.process({noteOff,15,61,0})); assert(r.pop(a) && a.row == 3);
    r.setMode(2); assert(!r.process(decode(note,3))); assert(r.pop(a) && a.row == 4);
    assert(!r.process(decode(off,3)));
    r.setMode(learn); assert(!r.process({cc,0,1,22})); assert(!r.process({cc,0,1,23}));
    assert(r.pop(a) && a.row == -1 && a.event.value == 22); assert(!r.pop(a));
    r.setMode(learn,true); assert(!r.process({cc,0,1,24})); assert(r.pop(a) && a.event.value == 24);
    r.setMode(1); assert(!r.process({cc,0,74,90})); assert(r.pop(a));
    auto old = a.token; r.setMode(0); assert(old != r.token());
    // Queue saturation must not block, or swallow a Note On without an action.
    Router<1> full; full.configure({Binding{noteOn,0,10,trigger,true}},{1}); full.setMode(1);
    for (int i=0;i<256;++i) { assert(full.process({noteOn,0,10,100})); assert(full.process({noteOff,0,10,0})); }
    assert(!full.process({noteOn,0,10,100})); assert(!full.process({noteOff,0,10,0}));
    int count=0; while(full.pop(a)) ++count; assert(count==256);
    std::cout << "MIDI command router tests passed\n";
}
