#pragma once
#include <stdint.h>
namespace hesufs {
// Stock-117 active-only UFS contribution. No absolute addresses or vote
// units are portable between command DB revisions. Caller owns the voter.
struct CanoeIcc {
    enum { SN2, SN0, SH1, SH0, ACV, MC0, CN0, count };
    struct Resource { unsigned address, unit, width, vcd; };
    struct Command { unsigned address, data, group, index; };
    Resource res[count]{};
    unsigned target[count]{};
    // RSC errors 1..13 refer to the hardware transaction, 14..21 precede it.
    enum { NoBuffer=14, NoMap, BadHeader, NoBcm, BadEntry, Missing, BadScale, BadGear };
    unsigned found=0,error=0;
    bool planned=false;
    bool fail(unsigned code){error=code;return false;}
    static bool maskOnly(unsigned k){return k==SH1 || k==ACV || k==CN0;}
    static uint32_t le(const uint8_t *p,unsigned n){
        uint32_t v=0;
        while(n)v=(v<<8)|p[--n];
        return v;
    }
    bool parse(const uint8_t *db,unsigned size){
        found=0;error=0;planned=false;
        if(!db || size<144 || le(db+4,4)!=0x0c0330db)return fail(BadHeader);
        bool bcm=false;
        constexpr char names[count][8]={"SN2","SN0","SH1","SH0","ACV","MC0","CN0"};
        for(unsigned i=0;i<8;i++){
            auto s=db+8+i*16;
            if(le(s,2)!=5)continue; // CMD_DB_HW_BCM
            bcm=true;
            unsigned table=144+le(s+2,2),aux=144+le(s+4,2),n=le(s+6,2);
            if(table>size || aux>size || n>(size-table)/24)return fail(BadEntry);
            for(unsigned j=0;j<n;j++){
                auto e=db+table+24*j;
                for(unsigned k=0;k<count;k++){
                    unsigned c=0;while(c<8 && e[c]==unsigned(names[k][c]))++c;
                    if(c!=8)continue;
                    unsigned off=aux+le(e+22,2),len=le(e+20,2);
                    if((found&(1u<<k)) || len<8 || off>size || len>size-off)return fail(BadEntry);
                    auto a=db+off;
                    Resource r={le(e+16,4),le(a,4),le(a+4,2),a[6]};
                    if(((r.address>>16)&7)!=5 || (r.address&3))return fail(BadEntry);
                    // One-hot enable requests never use the bandwidth divisor.
                    if(!maskOnly(k) && (!r.unit || !r.width))return fail(BadScale);
                    for(unsigned b=0;b<count;b++)
                        if((found&(1u<<b)) && res[b].address==r.address)return fail(BadEntry);
                    res[k]=r;found|=1u<<k;
                }
            }
        }
        return found==(1u<<count)-1 || fail(bcm?Missing:NoBcm);
    }
    static uint64_t divide(uint64_t value,unsigned divisor){
        return value && value<divisor?1:value/divisor;
    }
    bool plan(unsigned gears){
        planned=false;
        if(error && error!=BadGear)return false;
        if(found!=(1u<<count)-1)return fail(Missing);
        if(gears!=0x05050202)return fail(BadGear);
        error=0;
        // Both HS series have the same G5x2 values. Only peak is requested.
        for(unsigned i=0;i<count;i++){
            if(maskOnly(i)){target[i]=i==ACV?2:1;continue;}
            if(!res[i].unit || !res[i].width)return fail(BadScale);
            uint64_t v=divide(5836800ull*res[i].width,i==MC0?4:16);
            v=divide(v*1000,res[i].unit);
            target[i]=v>0x3fff?0x3fff:unsigned(v);
        }
        planned=true;return true;
    }
    // Other votes are from the shared owner's current aggregate, excluding
    // this client. Rebuild on every change, including release.
    bool compose(const unsigned *other,bool active,Command (&out)[count]) const {
        if(!planned || !other || found!=(1u<<count)-1)return false;
        for(unsigned i=0;i<count;i++){
            if(!target[i] || other[i]>>28)return false;
            unsigned x=other[i]>>14,y=other[i]&0x3fff;
            if(active){
                if(maskOnly(i))y|=target[i];
                else if(y<target[i])y=target[i];
            }
            unsigned data=(x<<14)|y;
            if(data)data|=1u<<29;
            unsigned j=i;
            while(j && out[j-1].group>res[i].vcd){out[j]=out[j-1];--j;}
            out[j]={res[i].address,data,res[i].vcd,i};
        }
        for(unsigned i=0;i<count;i++)
            if(i+1==count || out[i+1].group!=out[i].group)out[i].data|=1u<<30;
        return true;
    }
};
}
