#pragma once
#include <stdint.h>
#include "wake_evidence.h"
namespace hesufs {
// Isolated D121 experiment, never called by the normal host or passive build.
// No HCE, PHY, interrupt enable, task list, SMMU, or storage writes.
struct BatchReport {
    uint32_t stage=0, error=0, lanes=0, device=0, door=0, status=0, note=0,
             ocs=~0u, header=0, restored=0, txBefore=0, txAfter=0, wake=0, reply=0, lengths=0, initFlag=~0u, polls=0, power=0, initialPower=0, sense=0;
    uint32_t gears=0, linkMode=0, deviceDepth=0, unitDepth=0;
    unsigned queueDepth() const {
        // A zero depth delegates to the other descriptor. Unknown pairs
        // retain the previous cap. Cap at the number of independently addressable UCDs.
        unsigned n=deviceDepth;
        if(unitDepth && (!n || unitDepth<n))n=unitDepth;
        return !n?2:n>64?64:n;
    }
    uint32_t raw[8]{}, mismatch=0, last=0, size=0, crc=0, checked=0, attention=0, lba=0;
};
constexpr unsigned readPagesForLink(unsigned gears,unsigned linkMode){
    unsigned rxGear=(gears>>16)&255, rxLanes=gears&255;
    unsigned mode=(linkMode>>20)&15, maximum=linkMode&255;
    return (rxGear>=2 && rxGear<=maximum && rxLanes==2 &&
            (mode==1 || mode==4)) ? (rxGear>=4 ? 14 : 12) : 8;
}
static_assert(readPagesForLink(0x05050202,0x110205)==14,"HES dual-lane HS-G5");
static_assert(readPagesForLink(0x05050201,0x110205)==8,"single lane");
static_assert(readPagesForLink(0x05050202,0x110204)==8,"inconsistent gear");
static_assert(readPagesForLink(0x04040202,0x220204)==8,"slow mode");
static_assert(readPagesForLink(0x03030202,0x110205)==12,"HS-G3");
static_assert((1+14)*4096<=65536-4096,"preserve exit record page");
template<class IO> auto currentOwner(IO &io,int)->decltype(io.heldCurrent()){return io.heldCurrent();}
template<class IO> bool currentOwner(IO &io,...){return io.held();}
template<class IO> void batch(IO &io,volatile uint32_t *w,uint32_t base,
                              uint64_t tr,uint64_t tm,BatchReport &r,bool probe=false,bool retain=false,unsigned requested=0,unsigned pages=1,bool measureLink=false,bool readDepth=false){
    if(r.stage)return;
    auto rd=[&](unsigned off){return io.read(off);};
    auto stop=[&](unsigned code){if(!r.error)r.error=code;};
    auto valid=[&](uint64_t list,unsigned run,bool full=true){
        return (full ? io.held() : currentOwner(io,0)) && rd(0x50)==list && !rd(0x54) && rd(0x60)==run &&
          rd(0x70)==tm && !rd(0x74) && !rd(0x78) && !rd(0x80) &&
          !rd(0x24) && rd(0x34)==1 && rd(0x30)==0x10f && !rd(0x300) && !rd(0x18);
    };
    auto idle=[&](uint64_t list,unsigned run,bool full=true){
        return valid(list,run,full) && !rd(0x58) && !rd(0x64) && rd(0x20)==0x400;
    };
    auto change=[&](unsigned run){
        io.write(0x60,run);
        for(unsigned i=0;i<50;i++){
            if(!io.held())return false;
            if(rd(0x60)==run)return true;
            io.wait();
        }
        return false;
    };
    r.stage=1;
    if(!w || (uintptr_t(w)&4095) || (base&65535) || base<0xbd220000 || base>=0xc0000000 ||
       tr<0xc0000000ULL || tr>0xffffe000ULL || (tr&4095) || tm!=tr+4096 ||
       (!requested && (!idle(tr,1) || !idle(tr,1))))return stop(1);
    if(!pages || pages>14 || (!requested && pages!=1))return stop(0x4b);
    if(requested){
        // Never merge across a volume or its hash table boundary.
        constexpr unsigned spans[][2]={{57510656,61049088},{61049088,61761280},
            {61761280,61774592},{61774592,61802236},{61802240,61807804},{61807872,61807976}};
        bool inside=false;
        for(auto &span:spans)
            if(requested>=span[0] && requested<=span[1]-pages)inside=true;
        if(!probe || !retain || !inside || !idle(base,1,false))return stop(0x4b);
        r.device=1;r.power=0x11;r.initFlag=0;
    }else{
    // PA_ConnectedTxDataLanes, selector 0. Require a new UIC completion.
    r.stage=2;io.progress(r);
    if(!idle(tr,1))return stop(2);
    io.write(0x20,0x400);
    if(rd(0x20) || !valid(tr,1) || rd(0x58))return stop(3);
    io.write(0x94,0x15610000);io.write(0x98,0);io.write(0x9c,0);
    if(rd(0x20) || !valid(tr,1) || rd(0x58))return stop(3);
    io.write(0x90,1);
    for(unsigned i=0;i<100;i++){
        r.status=rd(0x20);
        if(!io.held() || (r.status&~0x400u))return stop(4);
        if(r.status)break;
        io.wait();
    }
    if(!r.status)return stop(5);
    if(rd(0x98)&255)return stop(6);
    r.lanes=rd(0x9c);
    if(!r.lanes || r.lanes>2 || !idle(tr,1))return stop(7);
    // Only a newly observed transition justifies another DMA experiment.
    auto link=[&](bool exitH8,uint32_t &value,unsigned attribute=0x41){
        if(!idle(tr,1))return false;
        io.write(0x20,0x400);
        if(rd(0x20) || !valid(tr,1) || rd(0x58) || rd(0x64))return false;
        io.write(0x94,exitH8?0:(attribute<<16));io.write(0x98,0);io.write(0x9c,0);
        if(!valid(tr,1) || rd(0x58) || rd(0x64))return false;
        const unsigned baseline=rd(0x20);
        if(baseline)return false;
        WakeEvidence evidence;
        io.write(0x90,exitH8?0x18:1);
        if(exitH8)r.wake=evidence.begin(true,true,baseline);
        for(unsigned n=0;n<150;n++){
            r.status=rd(0x20);
            if(!io.held() || rd(0x58) || rd(0x78) || rd(0x24) || rd(0x64) ||
               (r.status & ~(exitH8?0x420u:0x400u)))return false;
            if(exitH8){
                r.wake=evidence.sample(true,r.status,rd(0x98),rd(0x30));
                if(r.wake==WakeEvidence::observedExit){
                    if(r.status!=0x420 || !valid(tr,1) || rd(0x20)!=0x420)return false;
                    io.write(0x20,0x20);
                    return idle(tr,1);
                }
                if(r.wake!=WakeEvidence::pending && r.wake!=WakeEvidence::awaitingExit)return false;
            }else if(r.status==0x400){
                if(rd(0x98)&255)return false;
                value=rd(0x9c);
                return idle(tr,1);
            }
            io.wait();
        }
        if(exitH8)r.wake=evidence.expire();
        return false;
    };
    r.stage=0x10;io.progress(r);
    if(!link(false,r.txBefore))return stop(0x30);
    if(r.txBefore!=1)return stop(0x31);
    r.stage=0x11;io.progress(r);
    if(!link(true,r.txAfter))return stop(0x32);
    r.stage=0x12;io.progress(r);
    if(!link(false,r.txAfter))return stop(0x33);
    if(r.txAfter<2 || r.txAfter>7)return stop(0x34);
    if(measureLink){
        // UniPro PA attributes, local DME_GET only. Keep the negotiated PHY untouched.
        constexpr unsigned attributes[]={0x1568,0x1583,0x1560,0x1580,0x1571,0x156a,0x1587};
        for(unsigned i=0;i<7;i++){
            uint32_t v=0;
            if(!link(false,v,attributes[i]) || v>255)return stop(0x60+i);
            if(i<4)r.gears=(r.gears<<8)|v;
            else r.linkMode=(r.linkMode<<8)|v;
        }
    }
    r.stage=3;io.progress(r);
    if(!idle(tr,1) || !change(0) || !idle(tr,0))return stop(8);
    io.write(0x50,base);
    if(!idle(base,0) || !change(1) || !idle(base,1))return stop(9);
    auto send=[&](unsigned opcode,bool unit=false){
        const unsigned size=readDepth && opcode==1 && !unit?36:28;
        bool start=opcode==0x1b, query=opcode!=0 && !start, power=opcode==3, flag=power || opcode==5;
        r.stage=start?12:power?11:flag?9:query?5:4;r.ocs=~0u;r.header=0;io.progress(r);
        if(!idle(base,1))return stop(10);
        // One slot and matching tag zero. Reuse flag UCD only after confirmed completion.
        unsigned offset=start?1536:flag?3072:query?2048:1024;
        for(unsigned i=0;i<256;i++)w[i]=0;
        for(unsigned i=0;i<128;i++)w[offset/4+i]=0;
        w[0]=start?0x01000000:0x21000000;w[2]=15;w[4]=base+offset;
        w[6]=start?0x80010:flag?0x00080008:query?(0x00080008+size/4):0x00080008;
        w[7]=start?0x180000:flag?0x00100000:query?0x00180000:0x00100000;
        auto q=reinterpret_cast<volatile uint8_t *>(w+offset/4);
        auto p=q+32;
        // UFSDxe 0xf36c, power condition ACTIVE, no data and no PRDT.
        if(start){q[0]=1;q[2]=0xd0;q[16]=0x1b;q[20]=0x10;}
        if(query){q[0]=0x16;q[5]=1;q[12]=opcode;q[13]=power?2:flag?1:unit?2:0;q[19]=flag?0:size;}
        io.sync();
        if(!idle(base,1) || w[2]!=15 || w[4]!=base+offset)return stop(11);
        io.write(0x58,1);
        for(unsigned i=0;i<500;i++){
            r.door=rd(0x58);r.status=rd(0x20);r.note=rd(0x64);
            if(!valid(base,1) || (r.door&~1u) || (r.note&~1u) ||
               (r.status&~0x401u))return stop(12);
            if(!r.door && r.note==1 && r.status==0x401){
                io.sync();
                r.ocs=w[2]&255;r.header=w[offset/4+8];
                if(r.ocs)return stop(13);
                if(query){
                    // Capture wire order before validating, without extra MMIO.
                    for(unsigned j=0;j<8;j++){
                        auto b=p+4*j;
                        r.raw[j]=(uint32_t(b[0])<<24)|(b[1]<<16)|(b[2]<<8)|b[3];
                    }
                    r.reply=(uint32_t(p[6])<<24)|(uint32_t(p[7])<<16)|(p[8]<<8)|p[10];
                    r.lengths=(uint32_t(p[11])<<24)|(p[19]<<16)|(p[32]<<8)|p[33];
                }
                if(start){
                    r.reply=(p[6]<<8)|p[7];
                    if(!p[10] && p[11]>=16 && p[11]<=32 && !p[32] &&
                       p[33]>=14 && p[33]+2<=p[11])
                        r.sense=(uint32_t(p[34])<<24)|(p[36]<<16)|(p[46]<<8)|p[47];
                    if(p[0]!=0x21 || p[2]!=0xd0 || p[3] || p[6] || p[7] ||
                       p[8] || p[10] || p[11])return stop(0x39);
                }else if(p[0]!=(query?0x36:0x20) || p[3]!=0 ||
                   p[6] || p[7] || p[8] || p[10])return stop(14);
                unsigned len=p[11];
                if(!query && len)return stop(15);
                if(flag){
                    // Bit order follows the checked response bytes.
                    r.mismatch=(p[5]!=1) | ((p[12]!=opcode)<<1) |
                        ((p[13]!=(power?2:1))<<2) | ((p[14]!=0)<<3) |
                        ((p[15]!=0)<<4) | ((len!=0)<<5) | ((p[18]!=0)<<6) |
                        ((p[19]!=0)<<7) | ((p[20]!=0)<<8) | ((p[21]!=0)<<9) |
                        ((p[22]!=0)<<10) | ((power?(p[23]!=0x11 && p[23]!=0x22 && p[23]!=0x33 && p[23]!=0x10 && p[23]!=0x20 && p[23]!=0x30 && p[23]!=0):p[23]>1)<<11);
                    if(r.mismatch)return stop(0x35);
                    if(power)r.power=p[23];else r.initFlag=p[23];
                }else if(unit){
                    if(p[5]!=1 || p[12]!=1 || p[13]!=2 || p[14] || p[15] ||
                       len<7 || len>size || p[18] || p[19]!=len || p[32]<len ||
                       p[33]!=2 || p[34] || !p[35])return stop(0x3a);
                    r.unitDepth=p[38];
                }else if(query){
                    if(p[5]!=1 || p[12]!=1 || p[13] || p[14] || p[15] ||
                       len<26 || len>size || p[18] || p[19]!=len || p[33] ||
                       // bLength reports the complete descriptor even for a prefix.
                       p[32]<len || (len<28 && p[32]!=len))return stop(16);
                    if(len>0x21)r.deviceDepth=p[32+0x21];
                    r.device=(uint32_t(p[48])<<24)|(uint32_t(p[49])<<16)|(uint32_t(p[56])<<8)|p[57];
                }
                if(!valid(base,1) || rd(0x58) || rd(0x64)!=1 || rd(0x20)!=0x401)return stop(17);
                io.write(0x64,1);io.write(0x20,1);
                if(!idle(base,1))return stop(18);
                return;
            }
            io.wait();
        }
        stop(19);
    };
    send(0);
    // Read bCurrentPowerMode before fDeviceInit. No Query writes.
    if(!r.error)send(3);
    r.initialPower=r.power;
    if(!r.error && r.power==0x33){
        send(0x1b);
        for(unsigned n=0;!r.error && n<10;n++){
            if(n)for(unsigned i=0;i<20;i++){
                if(!idle(base,1))return stop(0x37);
                io.wait();
            }
            send(3);
            if(r.power!=0x10)break;
        }
    }
    while(!r.error && r.power==0x11 && r.polls<16){
        if(r.polls)for(unsigned i=0;i<100;i++){
            if(!idle(base,1))return stop(0x37);
            io.wait();
        }
        ++r.polls;
        send(5);
        if(!r.initFlag)break;
    }
    if(!r.error && !r.initFlag && r.power==0x11){
        send(1);
        if(readDepth && !r.error)send(1,true);
    }
    }
#include "block_probe.inc"
    if(retain && probe && !r.error && (requested || r.checked==30)){
        r.stage=8;return;
    }
    bool pending=!r.error && r.initFlag==1;
    // Any uncertainty leaves the reservation pinned until reboot.
    if(r.error)return;
    r.stage=6;
    if(!idle(base,1) || !change(0) || !idle(base,0))return stop(20);
    io.write(0x50,uint32_t(tr));
    if(!idle(tr,0) || !change(1) || !idle(tr,1))return stop(21);
    r.restored=1;r.stage=pending?9:r.power!=0x11?11:8;
    if(pending)stop(0x36);else if(r.power!=0x11)stop(0x38);
}
}
