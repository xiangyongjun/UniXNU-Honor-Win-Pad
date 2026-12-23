#pragma once
#include "snapshot.h"
namespace hesufs {
// UFS and EFI use 4 KiB granules. XNU pmap takes native page numbers.
constexpr unsigned cpuPageFor4K(unsigned pn,unsigned shift){
    return shift==14 ? pn>>2 : pn;
}
static_assert(cpuPageFor4K(0xc2385,14)==0x308e1 && cpuPageFor4K(0xc2385,12)==0xc2385,"UFS ppnum");
struct ExitRecord {
    uint32_t data[16]{};
    bool valid=false;
    bool capture(const volatile uint32_t *page,uint32_t base,uint32_t tag){
        valid=false;
        auto p=page+16384-16;
        uint32_t hash=2166136261u;
        for(unsigned i=0;i<16;i++){
            data[i]=p[i];
            if(i<15)hash=(hash^data[i])*16777619u;
        }
        if((data[0]>>28)!=6u || (data[1]&~65535u)!=base || !tag || data[2]!=tag || data[15]!=hash)return false;
        for(unsigned i=0;i<16;i++)if(data[i]!=p[i])return false;
        return valid=true;
    }
    uint32_t runtimeProbe() const {return valid ? (data[0]>>24)&15u : 8u;}
    uint32_t imageProbe() const {return valid ? (data[1]>>12)&15u : 8u;}
    uint32_t pathProbe() const {return valid ? (data[0]>>20)&15u : 8u;}
    uint32_t hostProbe() const {return valid ? (data[0]>>16)&15u : 8u;}
    uint32_t exitDelta() const {return valid ? data[1]&4095u : 0xffffu;}
    uint32_t span(unsigned q) const {
        if(!valid || q!=0 || ((data[0]>>(8*q))&255)>=0xfa)return 0;
        return data[4+2*q]>>4;
    }
    static uint32_t pageClass(unsigned pn,uint64_t first,uint64_t last,
            uint64_t outsideFirst,uint64_t outsideLast,bool address,bool valid,bool loader){
        const uint64_t pa=uint64_t(pn)<<12;
        return 0x80u | unsigned(valid) | (unsigned(loader)<<1) | (unsigned(address)<<2) |
            (unsigned(pa>=first && pa<last)<<3) |
            (unsigned(pa>=outsideFirst && pa<outsideLast)<<4);
    }
    // Compare numeric page numbers only. No physical access or DMA grant.
    template<class Classify>
    uint32_t pageReport(unsigned shift,Classify classify) const {
        if(!valid || (shift!=12 && shift!=14) || (data[0]&0xffff)!=0x8585)return 0;
        uint64_t tr=(uint64_t(data[4]&15)<<32)|data[3];
        uint64_t tm=(uint64_t(data[6]&15)<<32)|data[5];
        unsigned off=span(0)&0x3fff, pages=span(0)>>14;
        if(!tr || (tr&4095) || tm!=tr+4096 || off+1>=pages)return 0;
        unsigned pn=unsigned(tr>>12);
        if(pn<off || pn-off+pages>(1u<<24))return 0;
        unsigned base=pn-off;
        // EFI span and queue addresses use 4 KiB units even on 16 KiB XNU.
        unsigned a=classify(pn),b=classify(pn+1);
        unsigned c=classify(base),d=classify(base+pages-1);
        return (a<<24)|(b<<16)|(c<<8)|d;
    }
    uint32_t inventory() const {return valid ? data[6]>>4 : 0x0fffffffu;}
    uint32_t difference(const Snapshot &s,uint64_t tr,uint64_t tm) const {
        if(!valid)return 0xffff;
        const uint32_t fields[]={uint32_t(tr),uint32_t(tr>>32),uint32_t(tm),uint32_t(tm>>32),
            s.tdb,s.mdb,s.tr,s.tm,s.hcs,s.is,s.ie,s.hce};
        uint32_t diff=0;
        for(unsigned i=0;i<12;i++){
            bool high=i==1 || i==3;
            if((high && ((data[0]>>(i==1?0:8))&255)==0xfa) ||
               (data[3+i] & (high?15u:~0u))!=fields[i])diff|=1u<<i;
        }
        return diff;
    }
};
}
