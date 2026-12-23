#pragma once
#include "../ufs/context-io.h"
#include "../ufs/routes.h"
#include "../ufs/tlb.h"
namespace hes {
// HES QUP1's GPI master is SID 0xb6. The SE DMA master is SID 0xa3.
// The table pages themselves must never be reachable by either DMA channel.
struct GpiSpace {
    static constexpr unsigned bus=0x40000000, tables=0x4000, bytes=0x8000;
    static constexpr unsigned size=tables+bytes;
    static constexpr unsigned count=size/4096;
    // The IOVA is contiguous. The backing pages need not be physically
    // adjacent once the desktop has fragmented the allocator.
    static bool buildPages(uint64_t *root,const uint64_t (&page)[count]){
        if(!root || (uintptr_t(root)&4095))return false;
        for(unsigned i=0;i<count;++i){
            if(!page[i] || (page[i]&4095) || (page[i]>>36))return false;
            for(unsigned j=0;j<i;++j)if(page[i]==page[j])return false;
        }
        __builtin_memset(root,0,size);
        root[0]=page[1]|3;
        root[512+(bus>>30)]=page[2]|3;
        root[1024]=page[3]|3;
        for(unsigned n=0;n<bytes/4096;n++){
            // Coherent, inner shareable, nG, PXN/UXN. HW writes only the
            // event page and the three receive pages.
            bool writable=n==0 || n>=5;
            root[1536+n]=page[tables/4096+n]|(3ull<<53)|(writable?0xf47:0xfc7);
        }
        return true;
    }
    static bool build(uint64_t *root,uint64_t pa){
        uint64_t page[count];
        for(unsigned i=0;i<count;++i)page[i]=pa+i*4096;
        return buildPages(root,page);
    }
};

// This is a boot-lifetime platform allocation, serialized with UFS and USB.
// Require the idle reset state, then publish both exact SMRs last. Never reuse
// a firmware translation, invalidate a peer ASID or switch to bypass.
struct GpiDomain:hesufs::ContextIO {
    using Inv=hesufs::Inventory;
    static constexpr unsigned bank=Inv::gpiBank;
    // ARM_SMMU_CBAR_S1_BPSHCFG is bits 9:8, NSH is 3. The bank
    // selects the GR1 register. It must not be shifted into the value.
    static constexpr unsigned cbar=(1u<<16)|(15u<<12)|(3u<<8);
    hesufs::TouchRoutes routes{};
    unsigned m=0,r=0,qm=0,qr=0,oldCbar=0;
    bool wantGpi=true;
    static constexpr uint64_t tag=uint64_t(bank)<<48;
    volatile uint32_t *gr=nullptr;
    uint64_t pa=0;
    unsigned step=0,detail=0,ctl=0,oldMatch=0,oldRoute=0,oldQup=0,oldQupRoute=0;
    bool (*pause)(unsigned)=nullptr;
    static void barrier(){
#if defined(__aarch64__)
        __asm__ volatile("dsb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }
    bool waitUs(unsigned n){return pause && pause(n);}
    bool original(){
        return (!routes.dual() || (gr[m]==oldMatch && gr[r]==oldRoute)) &&
               gr[qm]==oldQup && gr[qr]==oldQupRoute;
    }
    bool contextOwned(unsigned a){
        return a==bank && gr && original() &&
               !gr[0x48/4] && readGr1(bank*4)==cbar && readGr1(0x800+bank*4)==1;
    }
    bool configured(){
        unsigned v=contextRead(0x10);
        return (v==0x38011 || v==0x38071) && contextRead(0x30)==0x803518 &&
            readContext64(0x20)==(tag|pa) && readContext64(0x28)==tag &&
            contextRead(0x38)==0xf404ff44 && !contextRead(0x3c);
    }
    bool live(){
        return step==8 && (!routes.dual() || (gr[m]==Inv::gpiMatch && gr[r]==bank)) &&
               gr[qm]==Inv::qupMatch && gr[qr]==bank &&
               !(faultStatus()&~0x600u) && contextRead(0)==ctl && readContext64(0x20)==(tag|pa);
    }
    bool attach(volatile uint32_t *base,volatile uint32_t *attrs,volatile uint32_t *cb,
                uint64_t root,const Inv &inv){
        if(step)return false;
        step=1;
        if(!base || base==attrs || base==cb || !inv.canPinGpi(routes) || !bindPages(bank,attrs,cb) ||
           !publishTables(root) || routes.dual()!=wantGpi)return false;
        gr=base;pa=root;
        step=2;
        if(routes.dual()){
            m=512+routes.gpi;r=768+routes.gpi;
            oldMatch=gr[m];detail=oldRoute=gr[r];
            if(oldMatch!=inv.match[routes.gpi] || !hesufs::TouchRoutes::idle(oldRoute))return false;
        }
        qm=512+routes.qup;qr=768+routes.qup;
        oldQup=gr[qm];oldQupRoute=gr[qr];
        detail=oldQupRoute;
        if(oldQup!=inv.match[routes.qup] || !hesufs::TouchRoutes::idle(oldQupRoute) || gr[0x48/4])return false;
        step=3;detail=oldCbar=readGr1(bank*4);
        // Detach139 clears both TTBRs and TCR. An unused bank may keep its
        // reset CBAR. The handoff bitmap must first confirm CB4 was released.
        if((oldCbar!=0x100ff && oldCbar!=0) || contextRead(0)!=0xe0 || contextRead(0x30) || readContext64(0x20) ||
           readContext64(0x28) || (faultStatus()&~0x600u) || contextRead(0x7f4))return false;
        unsigned attr=readGr1(0x800+bank*4),t2=contextRead(0x10);
        unsigned ma=contextRead(0x38),mb=contextRead(0x3c);
        if(attr>1 || (t2 && t2!=0x60) || ma==~0u || mb==~0u)return false;
        step=4;
        writeGr1(0x800+bank*4,1);writeGr1(bank*4,cbar);
        auto restore=[&](){
            if(!original() || contextRead(0x7f4))return;
            contextWrite(0,0xe0);
            if(contextRead(0)!=0xe0)return;
            writeContext64(0x20,0);writeContext64(0x28,0);
            contextWrite(0x10,t2);contextWrite(0x30,0);
            contextWrite(0x38,ma);contextWrite(0x3c,mb);
            writeGr1(bank*4,oldCbar);writeGr1(0x800+bank*4,attr);
        };
        detail=readGr1(bank*4);
        if(!contextOwned(bank)){restore();return false;}
        contextWrite(0x10,0x38011);contextWrite(0x30,0x803518);
        writeContext64(0x20,tag|pa);writeContext64(0x28,tag);
        contextWrite(0x38,0xf404ff44);contextWrite(0x3c,0);
        step=5;detail=contextRead(0x10);
        if(!configured() || !hesufs::syncAsid(*this,bank)){restore();return false;}
        step=6;contextWrite(0,0x1027);detail=ctl=contextRead(0);
        if((ctl!=0x21 && ctl!=0x27 && ctl!=0x1021 && ctl!=0x1027) || !configured() ||
           !contextOwned(bank) || (faultStatus()&~0x600u)){restore();return false;}
        step=7;
        if(routes.dual())gr[r]=bank;
        gr[qr]=bank;barrier();detail=gr[qr];
        if(detail==bank && gr[qm]==oldQup && (!routes.dual() || (gr[r]==bank && gr[m]==oldMatch))){
            gr[qm]=Inv::qupMatch;barrier();detail=gr[qm];
            if(detail==Inv::qupMatch){
                if(routes.dual()){gr[m]=Inv::gpiMatch;barrier();detail=gr[m];}
                step=8;
                if(live())return true;
                step=7;
            }
        }
        // Never revoke or redirect a match that has changed owner.
        if(routes.dual() && gr[m]==Inv::gpiMatch && gr[r]==bank){gr[m]=oldMatch;barrier();}
        if(gr[qm]==Inv::qupMatch && gr[qr]==bank){gr[qm]=oldQup;barrier();}
        if(routes.dual() && gr[m]==oldMatch && gr[r]==bank){gr[r]=oldRoute;barrier();}
        if(gr[qm]==oldQup && gr[qr]==bank){gr[qr]=oldQupRoute;barrier();}
        restore();
        return false;
    }
};
}
