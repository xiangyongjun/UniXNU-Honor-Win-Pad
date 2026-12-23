#pragma once
#include <stdint.h>
#include "../display/report154.h"
namespace hesusb {
// USB 2 full/high speed, EP0 only. Controller glue must cancel stale
// transfers on SETUP and call complete only for the matching status stage.
struct Control160 {
    enum Action { stall, data, status };
    struct Reply { Action action=stall; uint8_t bytes[96]{}; unsigned size=0; };
    unsigned address=0, config=0;
    enum Pending { none, setAddress, setConfig } pending=none;
    unsigned value=0;
    void reset(){address=config=value=0; pending=none;}
    void complete(bool ok){
        if(ok && pending==setAddress)address=value;
        if(ok && pending==setConfig)config=value;
        pending=none;
    }
    Reply setup(const uint8_t *s,unsigned len,uint16_t vid,uint16_t pid,const Report154 *report){
        pending=none;
        Reply r{};
        if(!s || len!=8 || !vid || vid==65535)return r;
        unsigned req=s[0]*256u+s[1], v=s[2]+256u*s[3], n=s[6]+256u*s[7];
        if(s[4] || s[5])return r;
        auto send=[&](const uint8_t *p,unsigned count){
            if(!n || count>sizeof(r.bytes))return;
            r.size=n<count?n:count;
            for(unsigned i=0;i<r.size;i++)r.bytes[i]=p[i];
            r.action=data;
        };
        const uint8_t dev[]={18,1,0,2,0,0,0,64,uint8_t(vid),uint8_t(vid>>8),
            uint8_t(pid),uint8_t(pid>>8),0,1,0,0,0,1};
        const uint8_t cfg[]={9,2,18,0,1,1,0,0x80,50,9,4,0,0,0,255,0,0,0};
        const uint8_t qual[]={10,6,0,2,0,0,0,64,1,0};
        const uint8_t zero[]={0,0};
        if(req==0x8006 && v==0x100)send(dev,sizeof(dev));
        else if(req==0x8006 && (v==0x200 || v==0x700)){
            send(cfg,sizeof(cfg));
            if(r.size>=2)r.bytes[1]=uint8_t(v>>8);
        }else if(req==0x8006 && v==0x600)send(qual,sizeof(qual));
        else if(req==5 && !config && v<128 && !n)pending=setAddress;
        else if(req==9 && address && v<=1 && !n)pending=setConfig;
        else if(req==0x8008 && address && !v && n==1){
            send(zero,1); r.bytes[0]=uint8_t(config);
        }else if(((req==0x8000 && address) || (req==0x8100 && config)) && !v && n==2)send(zero,2);
        else if(req==0x810a && config && !v && n==1)send(zero,1);
        else if(req==0x010b && config && !v && !n)r.action=status;
        else if(req==0xc05a && config && v==0x4845 && n==96 && report)
            send(reinterpret_cast<const uint8_t*>(report->text),96);
        if(pending!=none){value=v;r.action=status;}
        return r;
    }
};
}
