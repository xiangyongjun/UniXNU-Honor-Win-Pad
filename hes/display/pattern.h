#pragma once
#include <stdint.h>
static constexpr unsigned stripW=1280, stripH=128, stripStride=stripW*4;
static constexpr unsigned stripOffset=1136*5760+80*4;
static_assert(stripOffset+(stripH-1)*5760+stripStride<=2304*5760);
static void paintStrip(volatile uint32_t *p,unsigned frame) {
    constexpr uint32_t colors[]={0xffef476f,0xffffa045,0xffffdd57,0xff42d392,
                                0xff00c8e8,0xff367aff,0xff845bee,0xffec6edf};
    unsigned step=frame%30;
    unsigned marker=64+(step<=15?step:30-step)*76;
    for(unsigned y=0;y<stripH;y++) for(unsigned x=0;x<stripW;x++){
        unsigned delta=x>marker?x-marker:marker-x;
        uint32_t c=y<80?colors[x/160]:0xff102039;
        if(delta<24 && y>=88 && y<120)c=0xffffffff;
        p[y*stripW+x]=c;
    }
}
