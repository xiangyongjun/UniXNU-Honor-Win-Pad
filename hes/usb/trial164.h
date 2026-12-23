#pragma once
#include "session161.h"
#include "command163.h"
#include "audit157.h"
namespace hesusb {
// Only unpublished pages. No controller, MMIO backend or real USB identity.
struct Replay164 {
    volatile uint32_t *ring;
    Trb162::Page &transfer;
    Report154 report;
    uint16_t vid=0x1234,pid=1;
    Command163 queue{};
    unsigned pos=0,commands=0,params=0,direction=0;
    bool pending=false,released=false;
    bool readCmd(unsigned d,uint32_t &v){
        if(pending && d!=direction)return false;
        v=pending?0x10006:0;pending=false;return true;
    }
    bool writeParam(unsigned,unsigned i,uint32_t v){
        return i==params++ && v==(i==1?Trb162::bus:0);
    }
    bool writeCmd(unsigned d,uint32_t cmd){
        if(params!=3 || cmd!=0x406 || !(transfer.ctrl&1) || transfer.lo!=Trb162::bus+64 ||
           transfer.hi || pending)return false;
        direction=d;params=0;pending=true;++commands;return true;
    }
    bool owns(const volatile uint32_t *p){return !released && p==ring;}
    unsigned count(){
        constexpr unsigned trace[]={0x101,0x201,0x40,0x20c2,0x42,0x40,0x20c2,0x42,0x40,0x42,0x20c0,0x40};
        if(pos>=12)return ~0u;
        auto w=trace[pos];
        if(w==0x40 || w==0x42){
            if(direction!=((w>>1)&1) || !(transfer.ctrl&1))return ~0u;
            if(pos==2 || pos==5 || pos==8){
                constexpr uint8_t setup[][8]={{0,5,12},{0,9,1},{0xc0,0x5a,0x45,0x48,0,0,96}};
                if(transfer.size!=8 || transfer.ctrl!=0x823)return ~0u;
                for(unsigned i=0;i<8;i++)transfer.bytes[i]=setup[(pos-2)/3][i];
            }else if(pos==9){
                if(transfer.size!=96 || transfer.ctrl!=0x853)return ~0u;
                for(unsigned i=0;i<96;i++)if(transfer.bytes[i]!=uint8_t(report.text[i]))return ~0u;
            }else if(transfer.size || transfer.ctrl!=(pos==11?0x843u:0x833u))return ~0u;
            transfer.size=0;transfer.ctrl=transfer.ctrl&~1u;
        }
        ring[pos]=w;return 4;
    }
    bool ack(unsigned n){if(n!=4)return false;ring[pos++]=0;return true;}
    void acquire(){}
    void releaseFence(){}
    void waitOneMs(){}
    void waitOneUs(){}
    bool connect(){return queue.connect(*this);}
    bool cancel(){return queue.cancel();}
    bool onEndpoint(unsigned w,Control160 &c,bool &done){return queue.event(*this,w,c,done);}
    bool halt(unsigned){return true;}
    bool detachAndSync(unsigned){return true;}
    void freeDetached(){released=true;}
    void retain(){}
};
struct Trial164 {
    unsigned step=0;
    template<class K,class Check> bool run(Check check,Audit157 &audit){
        return runPinned<K>(check,audit,[](uint32_t){});
    }
    template<class K,class Check,class Probe>
    bool runPinned(Check check,Audit157 &audit,Probe probe){
        hesufs::Wired<K> mem;
        hesufs::Tables t;
        constexpr uint64_t bus=Trb162::bus-4096;
        auto root=mem.buildRoot(t,bus);
        if(!root)return false;
        step=1;
        auto data=mem.pin(8192);
        bool ok=false;
        if(data){
            uint64_t a=0,b=0,out=0;
            auto verify=[&](bool mapped){return audit.verify(mem,root,data,mapped,data+4096);};
            if(t.hesGeometry() && mem.physical(data,a) && mem.physical(data+4096,b) &&
               t.mapCoherentRW(bus,a) && t.mapCoherentRW(bus+4096,b)){
                step=2;
                if(verify(true)){
                    step=3;
                    uint32_t words[10]={0,0,audit.pass,audit.checked,audit.high};
                    Replay164 io{reinterpret_cast<volatile uint32_t*>(data),
                        *reinterpret_cast<Trb162::Page*>(data+4096),Report154(words,164)};
                    Session161 session;
                    if(session.run(io,io.ring,15)==Session161::delivered && io.released &&
                       io.commands==7 && io.pos==12 && session.events==12){
                        step=4;
                        ok=check() && verify(true);
                        for(unsigned i=0;ok && i<4096;i++)ok=!data[i];
                        if(ok){
                            probe(uint32_t(bus));
                            for(unsigned i=0;ok && i<4096;i++)ok=!data[i];
                            if(ok)step=5;
                        }
                    }
                }
                if(!t.update(bus,8192,true,[](uint64_t,size_t){return true;}) ||
                   t.translateRW(bus,out) || t.translateRW(bus+4096,out))ok=false;
                if(ok && verify(false))step=6;else ok=false;
            }
            __builtin_memset(data,0,8192);
            mem.unpin(data,8192);
        }
        mem.unpin(root,16384);
        if(!ok || !mem.empty())return false;
        step=7;return true;
    }
};
}
