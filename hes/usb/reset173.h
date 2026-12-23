#pragma once
#include "preflight172.h"
#include "../ufs/routes.h"
namespace hesusb {
// D172 halted device profile only. No endpoint commands or event-buffer writes.
struct Reset173 {
    unsigned stage=0;
    template<class Sync,class Sleep>
    void run(Preflight172 &usb,volatile uint32_t *d,volatile uint32_t *gr,
             volatile uint32_t *cb,Sync sync,Sleep sleep){
        if(usb.flags!=0x110 || !d || !gr || !cb)return;
        stage=1;
        hesufs::Inventory inv{};
        auto safe=[&](bool record){
            sync();
            auto r=inv.inspect([&](unsigned off){return gr[off/4];},record);
            if(r.errors || r.changed || r.usbMatches || r.ufsMatches!=1 || r.ufsRoute ||
               r.bankZero!=1 || gr[515]!=0x40 || gr[771]!=0x20003 || cb[0]!=0xe0 ||
               cb[22]!=0x400 || d[72]!=0x33313130 || d[68]!=0x102004)return false;
            for(unsigned i=0;i<116;i++)
                if((inv.match[i]>>31) && (inv.route[i]&0x300ff)==3)return false;
            return true;
        };
        auto read=[&](unsigned off){return d[off/4];};
        if(!safe(true))return;
        usb.sample(read,false);
        if(usb.flags!=0x110 || !safe(false) || d[449] || d[451]!=0x420004 ||
           d[456] || d[258] || d[259])return;
        stage=2;
        d[449]=1u<<30;
        sync();
        for(unsigned i=0;i<10;i++){
            sleep(20);sync();
            auto ctl=d[449];
            if(ctl&0x80000000u){stage=3;return;}
            if(ctl&(1u<<30))continue;
            stage=4;
            sleep(50);
            if(!safe(false))return;
            Preflight172 after{};
            after.sample(read,true);
            sleep(2);
            if(!safe(false))return;
            after.sample(read,false);
            usb=after;
            stage=after.flags?5:6;
            return;
        }
    }
};
}
