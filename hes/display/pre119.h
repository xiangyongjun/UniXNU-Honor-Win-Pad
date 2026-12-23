#pragma once
#include "bank114.h"
struct Hes119 { uint32_t is,fsr,task,run,lo,hi; };
template<class Read,class Fault>
static unsigned hesPre119(Hes119 &v,const HesUfsSample &initial,const Hes119 *prior,Read read,Fault fault){
    HesUfsSample now={};
    if(hesSample(now,read)!=9 || now.lo!=initial.lo || now.hi!=initial.hi ||
       (now.hcs&15)!=15)return 1;
    v.is=read(0x20);
    v.fsr=fault();
    v.task=read(0x78);
    v.run=read(0x80);
    v.lo=read(0x70); v.hi=read(0x74);
    if(v.fsr || fault()!=v.fsr)return 2;
    if((v.is|read(0x20))&0x00070884u)return 3;
    if(v.task || read(0x78) || read(0x58))return 4;
    if(v.run!=1 || !(v.lo|v.hi) || (v.lo&1023) || v.hi==0xffffffffu)return 5;
    if(read(0x70)!=v.lo || read(0x74)!=v.hi || read(0x80)!=v.run ||
       read(0x50)!=now.lo || read(0x54)!=now.hi || read(0x60)!=1 ||
       (prior && (prior->lo!=v.lo || prior->hi!=v.hi)))return 6;
    return 8;
}
