#pragma once
#include "preflight172.h"
#include "../ufs/routes.h"
namespace hesusb {
// D172 halted device profile only. Only clear disabled event address registers. Never access inherited memory.
struct Reset174 {
    unsigned stage=0;
    bool cleared=false;
    template<class Sync,class Sleep>
    void run(Preflight172 &usb,volatile uint32_t *d,volatile uint32_t *gr,
             volatile uint32_t *cb,Sync sync,Sleep sleep){
        const auto initial=usb.flags;
        if((initial!=0x110 && initial!=0x100) || !d || !gr || !cb)return;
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
        if(usb.flags!=initial || !safe(false) || d[449] || d[451]!=0x420004 ||
           d[456] || d[258] || d[259])return;
        auto detach=[&](){
            stage=4;
            if(!safe(false))return;
            usb.sample(read,false);
            if(usb.flags!=0x100 || d[449] || d[451]!=0x420004 || d[456] ||
               d[258] || d[259])return;
            d[256]=0;
            d[257]=0;
            sync();
            Preflight172 verify{};
            verify.sample(read,true);
            sleep(2);
            if(!safe(false))return;
            verify.sample(read,false);
            usb=verify;
            cleared=!verify.flags;
            stage=cleared?6:5;
        };
        if(initial==0x100){detach();return;}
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
            if(after.flags==0x100)detach();
            return;
        }
    }
};
}
