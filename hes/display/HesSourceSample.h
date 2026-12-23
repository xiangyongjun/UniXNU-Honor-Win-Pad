#pragma once
#include <stdint.h>
namespace hessample {
// Only positive finite RGB components count. Ignore alpha, signed zero,
// negative extended range, NaN and infinity. This does not model gamma.
inline bool positive(uint16_t v){return v && v<0x7c00;}
inline bool rgb(const uint8_t *p,bool half){
    if(!half)return p[0] || p[1] || p[2];
    for(unsigned i=0;i<6;i+=2)if(positive(p[i]|(uint16_t(p[i+1])<<8)))return true;
    return false;
}
struct Counts {unsigned corner,grid;};
// These are fixed regions of the HES panel, not window identifiers.
// Report counts only, never keep pixel samples after retiring the swap.
struct Bands {
    unsigned lit[3], edges[3], different;
};
inline bool sampleBands(unsigned n){
    return n && (n<=4 || !(n&(n-1)) || (n>=80 && n<256 && !(n&15)) ||
                  (n>=256 && n<=1024 && !(n&63)));
}
inline unsigned packed(const uint8_t *p,bool half,const uint8_t *table){
    if(!half)return (unsigned(p[2])<<16)|(unsigned(p[1])<<8)|p[0];
    auto channel=[&](unsigned i)->unsigned{
        const unsigned v=p[i*2]|(unsigned(p[i*2+1])<<8);
        return v<32768?table[v]:0;
    };
    return (channel(0)<<16)|(channel(1)<<8)|channel(2);
}
// A power-of-two-only trace always observes the same side of a double
// buffer. Count adjacent submissions from both slots, retaining only totals.
struct Points {unsigned slot,grid,mid,different;};
struct Trio {
    Points a,b,c;
    unsigned last,count;
    bool push(unsigned n,Points p){
        if(!n || p.slot>3 || n!=last+1)count=0;
        if(!n || p.slot>3){last=0;return false;}
        a=b;b=c;c=p;last=n;
        if(count<3)++count;
        return count==3 && sampleBands(n-1);
    }
};
inline bool sampleTrio(unsigned n){
    return n && (sampleBands(n-1) || sampleBands(n) || sampleBands(n+1));
}
inline bool measure(const void *base,uint64_t len,unsigned pitch,bool half,const uint8_t *table,
                    const uint32_t *copy,uint64_t bytes,unsigned slot,Points &out){
    const unsigned step=half?8:4;
    if(!base || (half && !table) || pitch!=1440*step || len<uint64_t(pitch)*2304 ||
       slot>3 || bool(copy)!=(slot<2) || (copy && bytes<1440ull*2304*4))return false;
    out={slot,0,0,0};
    const auto *src=static_cast<const uint8_t *>(base);
    auto sample=[&](unsigned x,unsigned y)->unsigned{
        const auto color=packed(src+y*pitch+x*step,half,table);
        if(copy)out.different+=(copy[y*1440+x]&0xffffffu)!=color;
        return color!=0;
    };
    for(unsigned y=24;y<2304;y+=48)
        for(unsigned x=24;x<1440;x+=48)out.grid+=sample(x,y);
    for(unsigned y=1028;y<1280;y+=8)
        for(unsigned x=596;x<848;x+=8)out.mid+=sample(x,y);
    return true;
}
inline bool bands(const void *base,uint64_t len,unsigned pitch,bool half,const uint8_t *table,
                  const uint32_t *converted,uint64_t bytes,Bands &out){
    const unsigned step=half?8:4;
    if(!base || (half && !table) || pitch!=1440*step || len<uint64_t(pitch)*2304 ||
       (converted && bytes<1440ull*2304*4))return false;
    const auto *src=static_cast<const uint8_t *>(base);
    out={};
    for(unsigned band=0;band<3;band++){
        const unsigned x0=band==0?32:band==1?768:80;
        const unsigned y0=band==2?2144:0;
        const unsigned spacing=band==2?8:4;
        for(unsigned y=y0;y<(band==2?2304:64);y+=spacing){
            unsigned last=0;
            for(unsigned x=x0;x<x0+(band==2?1280:640);x+=spacing){
                auto p=src+y*pitch+x*step;
                const unsigned color=packed(p,half,table);
                const unsigned r=color>>16,g=(color>>8)&255,b=color&255;
                const unsigned luma=(r+2*g+b)>>2;
                out.lit[band]+=color!=0;
                out.edges[band]+=x!=x0 && (last>luma+32 || luma>last+32);
                last=luma;
                if(converted)out.different+=(converted[y*1440+x]&0xffffffu)!=color;
            }
        }
    }
    return true;
}
inline bool read(const void *base,uint64_t len,unsigned pitch,bool half,Counts &out){
    const unsigned step=half?8:4;
    if(!base || pitch!=1440*step || len<uint64_t(pitch)*2304)return false;
    const auto *bytes=static_cast<const uint8_t *>(base);
    out={};
    for(unsigned y=0;y<64;y++)
        for(unsigned x=0;x<64;x++)out.corner+=rgb(bytes+y*pitch+x*step,half);
    // 45 x 72 cell centres, excluding the four already counted above.
    for(unsigned y=16;y<2304;y+=32)
        for(unsigned x=16;x<1440;x+=32)
            if(x>=64 || y>=64)out.grid+=rgb(bytes+y*pitch+x*step,half);
    return true;
}
}
