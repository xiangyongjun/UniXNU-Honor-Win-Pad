#pragma once
#include <stdint.h>
// HES apps_smmu GR0. Observe one SID (default UFS), never touch a context bank.
struct HesRoute {
    uint32_t id0,id1,control,fault,matches,slot,smr,s2cr;
};
template<class Read> static unsigned hesRoute(HesRoute &s, Read read, uint32_t sid=0x60U) {
    s={};
    s.slot=0xffffffffU;
    s.id0=read(0x20);
    const unsigned count=s.id0&255;
    if(s.id0==0xffffffffU || !(s.id0&(1U<<27)) || !count)return 1;
    s.id1=read(0x24);
    s.control=read(0);
    if(s.id1==0xffffffffU || s.control==0xffffffffU)return 1;
    s.fault=read(0x48);
    if(s.fault || (s.control&1))return 2;
    const bool extended=(s.control&8)!=0;
    if(extended && !(s.id0&256))return 1;
    const unsigned bits=extended?16:((s.id0>>9)&15);
    if(bits<7)return 1;
    const uint32_t width=(1U<<bits)-1;
    for(unsigned i=0;i<count;i++){
        uint32_t smr=read(0x800+i*4);
        if(smr==0xffffffffU)return 3;
        if(!extended && !(smr>>31))continue;
        if((smr^sid)&~(smr>>16)&width)continue;
        uint32_t route=read(0xc00+i*4);
        if(route==0xffffffffU)return 3;
        if(extended && !(route&1024))continue;
        if(!s.matches){s.slot=i;s.smr=smr;s.s2cr=route;}
        ++s.matches;
    }
    if(read(0)!=s.control || read(0x48)!=0)return 3;
    if(!s.matches)return (s.control&0x400)?4:5;
    if(s.matches!=1)return 6;
    if(read(0x800+4*s.slot)!=s.smr || read(0xc00+4*s.slot)!=s.s2cr)return 3;
    switch((s.s2cr>>16)&3){
        case 0:return (s.s2cr&255)<(s.id1&255)?8:3;
        case 1:return 9;
        case 2:return 7;
        default:return 3;
    }
}
#ifndef HES_ROUTE_ONLY
static void hesRoutePanel(volatile uint32_t *screen,unsigned pass,unsigned state,const HesRoute &s,bool drawE=true){
    const unsigned y=pass==1?340:1060;
    for(unsigned row=y;row<y+700;row++)
        for(unsigned x=0;x<panelW;x++)screen[row*panelW+x]=0xff101d32;
    char label[]="D108 P0 S0";
    label[6]+=pass;label[9]+=state;
    cardText(screen,panelW,85,y+20,label,20,state>=8?0xff50efbc:0xffffbd4a);
    hesRow(screen,y+144,'A',s.id0,s.id1);
    hesRow(screen,y+250,'B',s.control,s.fault);
    hesRow(screen,y+356,'C',s.matches,s.slot);
    hesRow(screen,y+462,'D',s.smr,s.s2cr);
    if(drawE)hesRow(screen,y+568,'E',0x60,s.matches==1?((s.s2cr>>16)&3):0xffffffffU);
}
#endif
