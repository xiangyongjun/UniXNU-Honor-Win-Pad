// HES-W00. Pure policy shared by the kernel and host simulations.
#pragma once
#include <stdint.h>
namespace hesdpu {
constexpr unsigned W=1440,H=2304,Stride=W*4,Bytes=Stride*H,Pages=Bytes/4096;
constexpr unsigned Panel=0xfc800000,Flush=0x20018;
constexpr unsigned Vig[]={0x2d000,0x36000,0x3f000,0x48000};
constexpr unsigned Dsi[]={0x18f000,0x190000};
// Stock msm_drm.ko sde_format_map[AB4H] and sde_hw_sspp_setup_format_v1.
// RGhA memory is R16,G16,B16,A16 in increasing address order.
constexpr unsigned HalfStride=2*Stride,HalfBytes=2*Bytes,HalfPages=2*Pages;
constexpr unsigned HalfFormat=0x23fff,HalfUnpack=0x03010002;
struct Source { unsigned format,unpack,pitch,op; };
inline bool linearBoot(const Source &s){
    return (s.format|0x100u)==0x237ffu &&
           (s.unpack==0x03020001u || s.unpack==0x03010002u) &&
           s.pitch==Stride && !(s.op&0xe001u);
}
struct Pipe {unsigned address,stride,size,xy;};
inline unsigned layout(const Pipe (&p)[4],unsigned address,unsigned pitch=Stride){
    unsigned right=0,mask=0;
    for(unsigned i=0;i<4;i++){
        if(p[i].address!=address){
            if(p[i].address || p[i].size)return 0;
            continue;
        }
        const unsigned width=p[i].size&65535;
        if(!width || width>W-right || (p[i].size>>16)!=H ||
           p[i].xy!=right || (p[i].stride&65535)!=pitch)return 0;
        right+=width;
        mask|=1u<<i;
    }
    // CTL0 VIG0..2, VIG3 (bit 18) and CTL (bit 17).
    return right==W ? (mask&7)|((mask&8)<<15)|(1u<<17) : 0;
}
inline bool validPage(uint64_t pa){
    return pa && !(pa&4095) && pa<(1ull<<40) && (pa<Panel || pa>=uint64_t(Panel)+Bytes);
}
inline bool advances(unsigned a,unsigned b){
    return a!=~0u && b!=~0u && b!=a && unsigned(b-a)<=32;
}
inline bool ready(unsigned submitted,unsigned retired){
    return !submitted || int32_t(retired-submitted)>=0;
}
struct Edge {
    unsigned last=0;
    uint64_t sent=0,seen=0;
    bool disabled=false,primed=false;
    // Throttle faster panels to the advertised cadence. No catch-up bursts.
    bool poll(unsigned frame,uint64_t now,uint64_t interval,bool stamp=false){
        if(disabled || !interval)return true;
        // The copy and the timer share a work loop. A full conversion can
        // occupy 2-4 ticks. Preserve the last real edge across those gaps.
        const bool restart=!primed || now<seen || now-seen>=interval*8;
        seen=now;
        if(frame==~0u){disabled=true;return true;}
        if(restart){primed=true;last=frame;sent=now;return false;}
        const bool fresh=stamp ? frame!=last && frame-last<0x80000000u : advances(last,frame);
        if(!fresh){
            if(now-sent>=interval*3){disabled=true;return true;}
            return false;
        }
        last=frame;
        if(now-sent<interval*7/8)return false;
        sent=now;
        return true;
    }
};
}
