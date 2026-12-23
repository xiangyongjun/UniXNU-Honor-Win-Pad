#pragma once
#include "session161.h"
#include "command163.h"
#include "audit157.h"
namespace hesusb {
// Only unpublished pages. No controller, MMIO backend or real USB identity.
struct Replay189 {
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
        // Software host: short device, address, full device, configuration
        // header and body, configure, then fetch the diagnostic record.
        constexpr uint8_t setup[][8]={
            {0x80,6,0,1,0,0,8},{0,5,12},{0x80,6,0,1,0,0,18},
            {0x80,6,0,2,0,0,9},{0x80,6,0,2,0,0,18},{0,9,1},
            {0xc0,0x5a,0x45,0x48,0,0,96}};
        constexpr uint8_t device[]={18,1,0,2,0,0,0,64,0x34,0x12,1,0,0,1,0,0,0,1};
        constexpr uint8_t config[]={9,2,18,0,1,1,0,0x80,50,9,4,0,0,0,255,0,0,0};
        if(pos<2){ring[pos]=pos?0x201:0x101;return 4;}
        unsigned offset=pos-2,index=0;
        while(index<7 && offset>=(setup[index][6]?4u:3u)){
            offset-=setup[index][6]?4u:3u;
            ++index;
        }
        if(index>=7)return ~0u;
        const unsigned n=setup[index][6];
        if(offset==(n?2u:1u)){ring[pos]=n?0x20c0:0x20c2;return 4;}
        bool in=offset && (!n || offset==1);
        if(direction!=unsigned(in) || !(transfer.ctrl&1))return ~0u;
        if(!offset){
            if(transfer.size!=8 || transfer.ctrl!=0x823)return ~0u;
            for(unsigned i=0;i<8;i++)transfer.bytes[i]=setup[index][i];
        }else if(n && in){
            if(transfer.size!=n || transfer.ctrl!=0x853)return ~0u;
            for(unsigned i=0;i<n;i++){
                uint8_t expected=index==6?uint8_t(report.text[i]):index<3?device[i]:config[i];
                if(transfer.bytes[i]!=expected)return ~0u;
            }
        }else if(transfer.size || transfer.ctrl!=(n?0x843u:0x833u))return ~0u;
        transfer.size=0;transfer.ctrl=transfer.ctrl&~1u;
        ring[pos]=in?0x42:0x40;return 4;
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
// Unpublished transfer page only. Do not issue DEPCMD or publish a root.
template<class Read,class Sync>
unsigned prepare189(Trb162::Page &page,Read read,Sync sync){
    unsigned issue=0;
    const unsigned offsets[]={449,451,456,515,519,256,257,258,259};
    unsigned first[9]={};
    auto sample=[&](bool initial){
        sync();
        for(unsigned i=0;i<9;i++){
            auto v=read(offsets[i]);
            if(initial)first[i]=v;
            else if(first[i]!=v)issue|=1;
            if(v==~0u)issue|=2;
            if(i==0?(v&0xc0000000u):i==1?v!=0x420004:i==2?v!=0:
               i<5?(v&0x400u):v!=0)issue|=4;
        }
    };
    sample(true);
    if(issue)return issue;
    __builtin_memset(&page,0,sizeof(page));
    Trb162 setup;
    if(!setup.arm(page,0))issue|=8;
    sample(false);
    if(page.lo!=Trb162::bus+64 || page.hi || page.size!=8 || page.ctrl!=0x823)issue|=16;
    auto bytes=reinterpret_cast<volatile uint8_t*>(&page);
    for(unsigned i=16;i<sizeof(page);i++)if(bytes[i])issue|=32;
    __builtin_memset(&page,0,sizeof(page));
    sync();
    for(unsigned i=0;i<sizeof(page);i++)if(bytes[i])issue|=64;
    return issue;
}
struct Trial189 {
    unsigned step=0;
    template<class K,class Check> bool run(Check check,Audit157 &audit){
        return runPinned<K>(check,audit,[](uint32_t,auto,auto&){});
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
                    Replay189 io{reinterpret_cast<volatile uint32_t*>(data),
                        *reinterpret_cast<Trb162::Page*>(data+4096),Report154(words,189)};
                    Session161 session;
                    if(session.run(io,io.ring,32)==Session161::delivered && io.released &&
                       io.commands==19 && io.pos==28 && session.events==28){
                        step=4;
                        ok=check() && verify(true);
                        for(unsigned i=0;ok && i<4096;i++)ok=!data[i];
                        if(ok){
                            probe(uint32_t(bus),[&](Audit157 &post){
                                return post.verify(mem,root,data,true,data+4096);
                            },io.transfer);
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
