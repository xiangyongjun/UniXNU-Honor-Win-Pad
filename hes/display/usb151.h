#pragma once
#include "usb150.h"
#include "../ufs/handoff138.h"
#include "../ufs/wired.h"

// No hardware sees this root. Never reuse this release path after attachment.
struct Event151 {
    unsigned step=0;
    template<class K> bool trial(){
        hesufs::Wired<K> mem;
        hesufs::Tables table;
        constexpr uint64_t io=0xa0000000;
        auto root=mem.buildRoot(table,io);
        if(!root)return false;
        step=1;
        auto data=mem.pin(4096);
        uint64_t pa=0,out=0;
        if(data&&table.hesGeometry()&&mem.physical(data,pa)&&table.mapCoherentRW(io,pa)){
            step=2;
            if(table.translateRW(io,out)&&out==pa&&!table.translateRW(io+4096,out)){
                step=3;
                if(table.update(io,4096,true,[](uint64_t,size_t){return true;})&&!table.translateRW(io,out))step=4;
            }
        }
        if(data)mem.unpin(data,4096);
        mem.unpin(root,16384);
        if(!mem.empty()||step!=4)return false;
        step=5;
        return true;
    }
};
struct Usb151 {
    Usb150 base;
    Event151 event;
    hesufs::Bank138 bank;
    unsigned state=0,words[4]={~0u,~0u,~0u,~0u};
    template<class K,class Map,class Sync,class Delay,class Mark,class Arg>
    void probe(Map map,Sync sync,Delay delay,Mark mark,Arg arg){
        using Reg=const volatile uint32_t*;
        Reg g=nullptr,d=nullptr,s=nullptr;
        base.probe([&](unsigned pa){
            auto p=map(pa);
            if(pa==0x139000)g=p;
            if(pa==0xa60c000)d=p;
            if(pa==0x15000000)s=p;
            return p;
        },sync,delay,[&](){state=base.state;mark();});
        state=base.state;
        if(state!=0x28)return;
        state=0x30;
        if(base.flags!=0x22||!g||!d||!s)return;
        auto stopped=[&](){
            sync();
            return g[1]==0xfa22f800&&g[6]==0x08000001&&g[36]==0x08000001&&g[37]==0x08000001&&
                d[72]==0x33313130&&d[68]==base.gctl&&d[449]==base.dctl&&
                d[451]==base.status&&!d[456];
        };
        state=0x31;mark();
        if(!stopped())return;
        // GEVNTADRLO/HI, GEVNTSIZ, GEVNTCOUNT index 0. Never follow this address.
        for(unsigned i=0;i<4;i++){
            words[i]=d[256+i];
            if(words[i]==~0u){state=0x32;return;}
        }
        hesufs::Inventory inv{};
        auto gr=[&](unsigned off){return s[off/4];};
        auto r=inv.inspect(gr,true);
        state=0x33;
        if(r.errors||r.usbMatches||r.ufsMatches!=1||r.ufsRoute||r.bankZero!=1||arg("rel139")!=0x13908)return;
        Reg cb=nullptr,attr=nullptr;
        uint64_t pair=0;
        auto readBank=[&](unsigned off,uint32_t &value){
            if(!cb)cb=map(0x15083000);
            if(!attr)attr=map(0x15001000);
            if(!cb||!attr)return false;
            if(off==0x100c)value=attr[3];
            else if(off==0x20||off==0x28){
                pair=*reinterpret_cast<const volatile uint64_t*>(cb+off/4);
                value=uint32_t(pair);
            }else if(off==0x24||off==0x2c)value=uint32_t(pair>>32);
            else if(!off||off==0x30||off==0x58)value=cb[off/4];
            else return false;
            sync();return true;
        };
        state=0x34;
        bank=hesufs::inspect138(inv,gr,readBank,arg("usb135a"),arg("usb135b"),arg("cb136a"),arg("cb136b"));
        if(bank.stage!=8)return;
        state=0x35;
        if(!event.trial<K>())return;
        delay(2);
        state=0x36;
        auto last=inv.inspect(gr,false);
        if(last.errors||last.changed||!stopped())return;
        for(unsigned i=0;i<4;i++)if(words[i]!=d[256+i])return;
        state=0x37;
    }
};
