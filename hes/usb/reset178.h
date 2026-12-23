#pragma once
#include "preflight172.h"
#include "../ufs/routes.h"
namespace hesusb {
// D172 halted device profile only. Only probe while halted, with endpoints disabled and no USB route. Never access inherited memory.
struct Reset178 {
    unsigned stage=0, probe=0;
    uint32_t sizeRead=~0u, sizeRestore=~0u;
    uint32_t observed=0, restored=~0u;
    bool cleared=false;
    uint32_t mask=0, firstBad=0, ctlRaw=0, statusRaw=0, phase=0;
    void check(unsigned bit, uint32_t value, uint32_t expected=0){
        if(value==expected)return;
        if(!mask)firstBad=value;
        mask|=1u<<bit;
    }
    template<class Sync,class Sleep>
    void run(Preflight172 &usb,volatile uint32_t *d,volatile uint32_t *gr,
             volatile uint32_t *cb,Sync sync,Sleep sleep,uint32_t bus=0){
        const auto initial=usb.flags;
        if((bus ? (bus!=0xa0000000u || initial!=0) : (initial!=0x110 && initial!=0x100)) || !d || !gr || !cb)return;
        stage=1;
        hesufs::Inventory inv{};
        auto safe=[&](bool record){
            sync();
            auto r=inv.inspect([&](unsigned off){return gr[off/4];},record);
            ++phase;
            check(0,r.errors); check(1,r.changed); check(2,r.usbMatches);
            check(3,r.ufsMatches,1); check(4,r.ufsRoute); check(5,r.bankZero,1);
            check(6,gr[515],0x40); check(7,gr[771],0x20003);
            check(8,cb[0],0xe0); check(9,cb[22],0x400);
            check(10,d[72],0x33313130); check(11,d[68],0x102004);
            for(unsigned i=0;i<116;i++)
                if((inv.match[i]>>31) && (inv.route[i]&0x300ff)==3){
                    check(12,i+1);break;
                }
            if(mask){ctlRaw=d[449];statusRaw=d[451];}
            return !mask;
        };
        auto ready=[&](unsigned expected){
            check(13,usb.flags,expected);
            ctlRaw=d[449];statusRaw=d[451];
            // Linux DWC3_DCTL_NYET_THRES_MASK (bits 23:20).
            // Accept only the two observed halted profiles, with stable readback.
            if(ctlRaw!=0 && ctlRaw!=0x00f00000u)check(14,ctlRaw);
            else check(14,ctlRaw,usb.first[1]);
            check(15,statusRaw,0x420004);
            check(16,d[456]);check(17,d[258]);check(18,d[259]);
            return !mask;
        };
        auto read=[&](unsigned off){return d[off/4];};
        if(!safe(true))return;
        usb.sample(read,false);
        if(!safe(false) || !ready(initial))return;
        if(bus){
            // No route or RUN_STOP. INTMASK suppresses interrupts only.
            probe=1;
            if(d[256] || d[257])return;
            d[256]=bus;
            sync();
            observed=d[256];
            if(observed!=bus)return;
            probe=2;
            if(!safe(false) || !ready(0) || d[257] || d[256]!=bus)return;
            // DWC3 GEVNTSIZ0: INTMASK and one page. Never acknowledge events.
            constexpr uint32_t size=0x80001000u;
            probe=5;
            d[258]=size;
            sync();
            sizeRead=d[258];
            const auto count=d[259];
            if(d[449]!=ctlRaw || d[451]!=0x420004 || d[456] ||
               d[256]!=bus || d[257] || d[258]!=sizeRead)return;
            d[258]=0;
            sync();
            sizeRestore=d[258];
            if(sizeRestore)return;
            probe=6;
            if(!safe(false) || !ready(0) || d[256]!=bus || d[257])return;
            d[256]=0;
            sync();
            restored=d[256];
            check(19,sizeRead,size);
            check(20,count);
            if(restored)return;
            probe=3;
            sleep(2);
            if(!safe(false))return;
            usb.sample(read,false);
            if(!ready(0))return;
            stage=6;
            probe=4;
            return;
        }
        auto detach=[&](){
            stage=4;
            if(!safe(false))return;
            usb.sample(read,false);
            if(!ready(0x100))return;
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
        d[449]=ctlRaw | (1u<<30);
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
