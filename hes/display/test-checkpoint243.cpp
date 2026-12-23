#include "checkpoint243.h"
#include <cassert>
#include <algorithm>
#include <thread>
#include <vector>

int main(){
    constexpr auto size=panelW*panelH;
    std::vector<uint32_t> pixels(size,0xff081433),expected=pixels;
    Checkpoint243 display;
    display.mark(1);
    display.open(pixels.data());
    display.mark(0);
    display.mark(39);
    display.mark(~0u);
    assert(!display.seen && pixels==expected);
    for(unsigned code=1;code<=38;++code){
        unsigned slot=code-1;
        const char *hex="0123456789ABCDEF";
        char label[]={hex[code>>4],hex[code&15],0};
        if(slot<30)cardText(expected.data(),panelW,666+70*(slot%10),341+46*(slot/10),label,8,
                 (code==10 || code==13 || code==20 || code==23)?0xffffbd4a:0xff68fff0);
        else cardText(expected.data(),panelW,385+70*((slot-30)%4),341+46*((slot-30)/4),
                      label,8,0xffffe990);
        display.mark(code);
        assert(display.seen==((1ull<<code)-1) && pixels==expected);
    }
    display.close();
    Checkpoint243 concurrent;
    std::fill(pixels.begin(),pixels.end(),0xff081433);
    concurrent.open(pixels.data());
    std::thread workers[4];
    for(auto &t:workers)t=std::thread([&](){
        for(unsigned i=38;i>0;--i)concurrent.mark(i);
    });
    for(auto &t:workers)t.join();
    assert(pixels==expected && concurrent.seen==((1ull<<38)-1));
    concurrent.sample(13,0);
    concurrent.sample(0,0x10000);
    assert(pixels==expected && concurrent.seen==((1ull<<38)-1));
    const unsigned values[]={0x35c2,0x032e,0x0bff,0xaeeB,0x0000,0xffff,0x542f,0xe064,0x1234,0x5678,0x9021,0xc020,0x3027};
    const char *labels[]={"P35C2","C032E","S0BFF","DAEEB","E0000","FFFFF","A542F","BE064","41234","55678","69021","7C020","K3027"};
    for(unsigned i=0;i<13;i++)
        cardText(expected.data(),panelW,85+(i<6?220*i:135*(i-6)),i<6?477:510,labels[i],6,0xffffe990);
    for(auto &t:workers)t=std::thread([&](){
        for(unsigned i=0;i<13;i++)concurrent.sample(i,values[i]);
    });
    for(auto &t:workers)t.join();
    for(unsigned i=0;i<13;i++)concurrent.sample(i,values[i]^0xffff);
    assert(pixels==expected && concurrent.seen==((1ull<<51)-1));
    concurrent.irq(0);concurrent.irq(13);
    assert(pixels==expected);
    for(unsigned i=1;i<=12;i++){
        char label[]={"0123456789ABC"[i],0};
        cardText(expected.data(),panelW,1030+(i-1)*30,510,label,6,
                 (i==4||i==6)?0xffffbd4a:0xff68fff0);
    }
    for(auto &t:workers)t=std::thread([&](){
        for(unsigned n=1;n<=12;n++)concurrent.irq(n);
    });
    for(auto &t:workers)t.join();
    assert(pixels==expected && concurrent.seen==((1ull<<63)-1));
    for(unsigned j=540*panelW;j<size;j++)assert(pixels[j]==0xff081433);
    Checkpoint243 late;
    late.open(pixels.data());
    late.close();
    std::fill(pixels.begin(),pixels.end(),0);
    late.mark(8);late.irq(1);
    late.sample(1,0);
    concurrent.mark(17);
    assert(!late.seen);
    for(auto p:pixels)assert(!p);
    // Verify preflight failure, no callback, late publication, and refresh.
    std::fill(pixels.begin(),pixels.end(),0xff081433);
    expected=pixels;
    Checkpoint243::labels(pixels.data());
    for(unsigned i=0;i<13;i++){
        char name[]={"PCSDEFAB4567K"[i],0};
        cardText(expected.data(),panelW,85+(i<6?220*i:135*(i-6)),i<6?477:510,name,6,0xffffe990);
    }
    assert(pixels==expected);
    Checkpoint243::summary(pixels.data(),0x37,48,7,0,0);
    auto blank=expected;
    cardText(expected.data(),panelW,85,430,"S37 P30 B7 D0 K0",9,0xffffe990);
    assert(pixels==expected);
    Checkpoint243 active;
    active.open(pixels.data());
    active.mark(17);
    active.sample(2,0xbff);
    expected=blank;
    cardText(expected.data(),panelW,85,430,"S37 P33 B3 DF K7",9,0xffffe990);
    cardText(expected.data(),panelW,666+6*70,387,"11",8,0xff68fff0);
    cardText(expected.data(),panelW,85+2*220,477,"S0BFF",6,0xffffe990);
    for(int t=15;t;t--)Checkpoint243::summary(pixels.data(),0x37,51,3,15,0xa4c812c7);
    assert(pixels==expected);
    // The side marks are below the title-only test surface.
    std::vector<uint32_t> full(panelW*panelH,0xff081433);
    auto want=full;
    Checkpoint243 side;
    side.open(full.data());
    side.side(12,1);side.side(20,2);side.side(13,0);side.side(13,3);
    for(unsigned i=0;i<7;i++){
        char label[]={"PESABCF"[i],char('1'+i%2),0};
        side.side(i+13,1+i%2);
        side.side(i+13,2-i%2);
        cardText(want.data(),panelW,100,1370+64*i,label,11,i%2?0xffffbd4a:0xff68fff0);
    }
    assert(full==want && side.sideSeen==127);
    side.progress(5,true);
    for(unsigned i=0;i<5;i++){
        side.progress(i,i==3);
        for(unsigned y=1550+i*52;y<1562+i*52;y++)
            std::fill_n(want.data()+y*panelW+1200,80,i==3?0xffffbd4a:0xff68fff0);
    }
    assert(full==want);
    side.close();
    side.progress(0,true);
    assert(full==want);
}
