#pragma once
#include <stdint.h>
struct HesUfsSample {
    uint32_t ver,cap,hce,hcs,mcq,run,db0,lo,hi,db1;
};
template<class Read> static unsigned hesSample(HesUfsSample &s,Read read) {
    s.ver=read(8);
    if(s.ver!=0x400)return 1;
    s.cap=read(0);
    if(s.cap!=0xd5c7031f)return 2;
    s.hce=read(0x34);
    if(s.hce!=1)return 3;
    s.hcs=read(0x30);
    if(s.hcs==0xffffffff || !(s.hcs&1))return 4;
    s.mcq=read(0x300);
    if(s.mcq&1)return 5;
    s.run=read(0x60);
    s.db0=read(0x58);
    s.lo=read(0x50);
    s.hi=read(0x54);
    s.db1=read(0x58);
    if(s.run!=1)return 6;
    if(s.db0 || s.db1)return 7;
    if(!(s.lo|s.hi) || (s.lo&1023) || s.hi==0xffffffff)return 8;
    return 9;
}
#include "row.h"
static void hesPanel(volatile uint32_t *screen,unsigned y,unsigned pass,unsigned state,const HesUfsSample &s){
    for(unsigned row=y;row<y+700;row++)
        for(unsigned x=0;x<panelW;x++)screen[row*panelW+x]=0xff101d32;
    char label[]="D107 P0 S0";
    label[6]+=pass;label[9]+=state;
    cardText(screen,panelW,85,y+20,label,20,state==9?0xff50efbc:0xffffbd4a);
    hesRow(screen,y+144,'A',s.ver,s.cap);
    hesRow(screen,y+250,'B',s.hce,s.hcs);
    hesRow(screen,y+356,'C',s.mcq,s.run);
    hesRow(screen,y+462,'D',s.db0,s.db1);
    hesRow(screen,y+568,'E',s.hi,s.lo);
}
