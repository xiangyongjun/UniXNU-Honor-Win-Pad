#pragma once
#include <stdint.h>
#include "canoe_pool.h"
namespace hesufs {
// Two IRQ rings and up to eight polling rings. Each ring keeps one slot
// empty. Exclusive transitions wait for both owners. Page 15 is never DMA.
struct CanoeMcq {
    static constexpr unsigned maxRings=10, ringBytes=(maxRings-2)*2048;
    static constexpr unsigned sgStride=640, highUcd=ringBytes+sgStride*CanoePool::staged;
    static constexpr unsigned extraBytes=highUcd+128*(CanoePool::slots-CanoePool::staged);
    static_assert(96+16*CanoePool::width<=sgStride && extraBytes==32768);
    static constexpr unsigned sgOffset(unsigned id){return CanoePool::bytes+ringBytes+id*sgStride;}
    static_assert(96+2*16==128,"both direct PRDs fit the normal command slot");
    bool directReady(const CanoePool::Job &j,unsigned base) const {
        auto valid=[&](uint64_t bus){
            return CanoePool::validClient(bus,j.pages,base) &&
                   (rings<=2 || bus+uint64_t(j.pages)*4096<=extraBus || bus>=extraBus+extraBytes);
        };
        if(j.second!=CanoePool::slots || !valid(j.client))return false;
        if(!j.client2)return !j.extra;
        return j.pages==CanoePool::width && j.extra==j.pages && valid(j.client2) &&
               CanoePool::sameGroup(j.lba,2*j.pages) &&
               (j.client2>=j.client+uint64_t(j.pages)*4096 || j.client>=j.client2+uint64_t(j.pages)*4096);
    }
    bool scatterReady(const CanoePool::Scatter &sg,unsigned pages,unsigned base) const {
        if(rings<=2 || !extraMem || !extraBus || !pages || sg.count!=pages || pages>CanoePool::width)return false;
        for(unsigned i=0;i<pages;i++){
            uint64_t pa=sg.pa[i];
            if(!CanoePool::validClient(pa,1,base) ||
               (pa<extraBus+extraBytes && extraBus<pa+4096))return false;
        }
        return true;
    }
    unsigned rings=2;
    uint64_t extraBus=0;
    volatile unsigned *extraMem=nullptr;
    unsigned pollCompleted=0,completedMask=0,maximumQueues=0;
    unsigned cfg=0, pos[maxRings]{}, failed=0, pairs=0, completed=0;
    unsigned peak=0,refills=0,macDepth=2;
    bool active=false;
    static constexpr unsigned op(unsigned q){return 0x21000+q*256;}
    static constexpr unsigned sq(unsigned q){return q<2?q*1024:CanoePool::bytes+(q-2)*2048;}
    static constexpr unsigned cq(unsigned q){return q<2?2048+q*1024:sq(q)+1024;}
    uint64_t bus(unsigned base,unsigned off) const {
        return off<CanoePool::bytes?uint64_t(base)+off:extraBus+(off-CanoePool::bytes);
    }
    volatile unsigned *ring(volatile unsigned *mem,unsigned off) const {
        return off<CanoePool::bytes?mem+off/4:extraMem+(off-CanoePool::bytes)/4;
    }
    static constexpr unsigned ucd(unsigned id){
        return id<CanoePool::staged?(id%4)*1024+512+(id/4)*128:
            CanoePool::bytes+highUcd+128*(id-CanoePool::staged);
    }
    unsigned budgetFor(unsigned lane) const {
        return lane>=2?16:macDepth<=16?8:(macDepth+1-lane)/2;
    }
    static constexpr unsigned tag(unsigned delta){
        return delta/1024+((delta%1024-512)/128)*4;
    }
    static constexpr unsigned event=1u<<20;
    static bool allowed(unsigned lba,unsigned pages,bool wide=false,bool merged=false){
        constexpr unsigned spans[][2]={{57510656,61049088},{61049088,61761280},
            {61761280,61774592},{61774592,61802236},{61802240,61807804},{61807872,61807976}};
        if(!pages || pages>(wide?CanoePool::width*(merged?2:1):14))return false;
        for(auto &s:spans)if(lba>=s[0] && lba<=s[1]-pages)return true;
        return false;
    }
    bool fault(unsigned code){if(!failed)failed=code;return false;}
    template<class IO> bool start(IO &io){
        // Only a clean rejection before the first mutation permits legacy I/O.
        if(!macDepth || macDepth>CanoePool::slots || active || failed || !io.held() || !io.mem || (uintptr_t(io.mem)&4095) ||
           (io.base&65535) || io.base<0xbd220000 || io.base>=0xc0000000)return false;
        auto r=[&](unsigned a){return io.rd(a);};
        auto set=[&](unsigned a,unsigned v){io.wr(a,v);return r(a)==v;};
        unsigned cap=r(4);
        cfg=((cap>>16)&255)*512;
        if(r(0)!=0xd5c7031f || r(8)!=0x400 || cap!=r(4) || (cap&255)<1 ||
           (cfg!=0x1000 && cfg!=0x2000 && cfg!=0x1c000) || r(0x300) || r(0x18) || r(0x24) ||
           r(0x20)!=0x400 || r(0x30)!=0x10f || r(0x34)!=1 || r(0x60)!=1 ||
           r(0x50)!=io.base || r(0x54) || r(0x58) || r(0x64) || r(0x78) || r(0x80) ||
           r(0x70)!=io.task || r(0x74) || !io.mapQueues(cfg))return false;
        maximumQueues=(cap&255)+1;
        // Only expand when the driver holds a separate wired allocation.
        if(extraMem && extraBus && !(extraBus&4095) && !(uintptr_t(extraMem)&4095) &&
           extraBus<=(1ull<<36)-extraBytes &&
           (extraBus+extraBytes<=io.base || extraBus>=uint64_t(io.base)+CanoePool::bytes)){
            unsigned possible=maximumQueues&~1u;
            rings=possible<maxRings?possible:maxRings;
            while(rings>2 && rings>macDepth)rings-=2;
        }
        for(unsigned q=0;q<rings;q++){
            unsigned a=cfg+64*q,b=op(q);
            if(r(a) || r(a+32) || r(b) || r(b+4) || r(b+128) || r(b+132) ||
               r(b+192) || r(b+196)){
                if(q<2)return false;
                rings=q&~1u;
                break;
            }
        }
        unsigned mac=r(0x380);
        if(mac==~0u || !io.held() || r(0x58) || r(0x64) || r(0x20)!=0x400)return false;
        if(!set(0x60,0))return fault(1);
#ifdef HES_UFS_S1
        if(!io.takeDomain())return fault(18);
#endif
        // The 48 extra UCDs are part of the extended allocation. On a
        // reduced ring count never allow the 16-entry SQ to wrap onto head.
        unsigned room=rings>2?rings*15:CanoePool::staged;
        if(macDepth>room)macDepth=room;
        for(unsigned i=0;i<1024;i++)io.mem[i]=0;
        io.sync(4096);
        if(rings>2){
            for(unsigned i=0;i<extraBytes/4;i++)extraMem[i]=0;
            io.syncData(CanoePool::bytes,extraBytes);
        }
        if(!set(0x380,(mac&~0x1ff00u)|((macDepth-1)<<8)))return fault(2);
        for(unsigned q=0;q<rings;q++){
            unsigned a=cfg+64*q,b=op(q);
            if(!io.held() || !set(a+4,unsigned(bus(io.base,sq(q)))) || !set(a+8,bus(io.base,sq(q))>>32) ||
               !set(a+12,b) || !set(a+16,b+64) ||
               !set(a+36,unsigned(bus(io.base,cq(q)))) || !set(a+40,bus(io.base,cq(q))>>32) ||
               !set(a+44,b+128) || !set(a+48,b+192) ||
               !set(a+32,0x8000007f) || !set(a,0x8000007f|(q<<16)))return fault(3);
        }
        if(!io.held() || !set(0x300,1))return fault(4);
        active=true;
        return true;
    }
    // Configuration is installed when MCQ is enabled. Verify each polled
    // queue on first use in a batch, before writing its first descriptor.
    template<class IO> bool queueIdle(IO &io,unsigned q,bool config=true) const {
        if(q>=rings)return false;
        auto r=[&](unsigned a){return io.snapshotRead(a);};
        unsigned a=cfg+64*q,b=op(q);
        if(config){
            bool bad=r(a)!=(0x8000007f|(q<<16)) || r(a+32)!=0x8000007f ||
                r(a+4)!=unsigned(bus(io.base,sq(q))) || r(a+8)!=(bus(io.base,sq(q))>>32) ||
                r(a+36)!=unsigned(bus(io.base,cq(q))) || r(a+40)!=(bus(io.base,cq(q))>>32) ||
                r(a+12)!=b || r(a+44)!=b+128 || r(a+16)!=b+64 || r(a+48)!=b+192;
            io.snapshotEnd();
            if(bad)return false;
        }
        bool busy=r(b)!=pos[q] || r(b+4)!=pos[q] ||
            r(b+128)!=pos[q] || r(b+132)!=pos[q] || r(b+192) || r(b+196);
        io.snapshotEnd();
        return !busy;
    }
    template<class IO> bool drained(IO &io,bool full=true,unsigned mask=~0u,bool config=true){
        if(!active || failed || !(full?io.held():io.current()))return false;
        // Read-only snapshots only. Finish each mapped page even on mismatch.
        auto r=[&](unsigned a){return io.snapshotRead(a);};
        bool bad=r(0x300)!=1 || r(0x60) || r(0x24) || r(0x20)!=0x400 ||
                 r(0x34)!=1 || r(0x18) || r(0x78) || r(0x80);
        io.snapshotEnd();
        if(bad)return false;
        for(unsigned q=0;q<rings;q++)
            if((mask&(1u<<q)) && !queueIdle(io,q,config))return false;
        return true;
    }
    template<class IO> bool read(IO &io,unsigned lba,unsigned pages){
        if(!allowed(lba,pages))return fault(5);
        return issue(io,lba,pages>7?7:pages,4096,lba+7,pages>7?pages-7:0,8*4096,false);
    }
    // Each ring has a single producer and completion owner. Slot numbers
    // are global task tags. The first 16 UCDs share the original ring page.
    // Never clear a live CQ or another tag's cache line.
    template<class IO,class Feed> bool stream(IO &io,Feed &feed){
        if((io.base&(CanoePool::bytes-1)) || io.base<0xbd220000 ||
           io.base>0xc0000000-CanoePool::bytes || !drained(io))return fault(17);
        if(!io.arm(2)){io.disarm(2);return fault(9);}
        bool ok=pump(io,feed,2);
        if(!io.disarm(2) || !ok)return fault(12);
        if(io.rd(0x20)&event)io.wr(0x20,event);
        return drained(io,false) || fault(14);
    }
    // For parallel mode each worker gets a private engine snapshot. Only the
    // assigned ring is touched. The coordinator merges after both have exited.
    template<class IO,class Feed> bool pump(IO &io,Feed &feed,unsigned lane){
        unsigned tail[maxRings]{}, depth[maxRings]{};
        uint8_t owner[CanoePool::slots];
        for(unsigned i=0;i<rings;i++)tail[i]=pos[i];
        for(auto &slot:owner)slot=maxRings;
        unsigned live=0,polling=0;
        struct Pending {uint8_t pages,extra,second;bool client,sg;};
        Pending activeJob[CanoePool::slots]{};
        static_assert(sizeof(activeJob)+sizeof(owner)<=512,"bounded MCQ worker stack");
        unsigned submitted=0,waits=0,stalled=0;
        unsigned limit=lane<2?(macDepth+1-lane)/2:macDepth;
        unsigned budget=budgetFor(lane);
        if(lane<2){
            if(completed>=budget)return true;
            budget-=completed;
        }
        // IRQ queues were checked before arming. completedMask belongs to
        // this lane and batch, including refills after a late peer arrival.
        unsigned checked=lane<2?(completedMask|3u):~0u;
        auto abort=[&](unsigned code){return fault(code);};
        auto mem=io.mem;
        for(;;){
            // Bound the shared UFS/USB lease even under continuous load.
            while(submitted<budget && live<limit){
                CanoePool::Job job{};
                unsigned id=feed.pop(job);
                if(id==CanoePool::slots)break;
                unsigned pages=job.pages+job.extra;
                if((job.client2 && (!job.client || job.sg)) ||
                   (job.sg && (job.extra || !job.client || job.sg->pa[0]!=job.client ||
                       !scatterReady(*job.sg,job.pages,io.base))) ||
                   (!job.sg && job.client && !directReady(job,io.base)) ||
                   id>=CanoePool::slots ||
                   (id>=CanoePool::staged && (id>=macDepth || rings<=2 || !job.client || job.sg)) ||
                   (!job.client && !CanoePool::fits(id,job.pages)) ||
                   owner[id]!=maxRings || job.state!=CanoePool::Active ||
                   (!job.client && job.extra && (job.second==id || !CanoePool::fits(job.second,job.extra) ||
                    owner[job.second]!=maxRings)) || !allowed(job.lba,pages,true,job.extra!=0))return abort(17);
                unsigned q=lane<2?lane:unsigned(depth[0]>depth[1]);
                // Keep isolated reads interrupt-driven. Spread bursts over
                // the additional polling queues of the same owner.
                if(lane<2)for(unsigned i=lane+2;i<rings;i+=2)
                    if(depth[i]<depth[q])q=i;
                if(!(checked&(1u<<q))){
                    if(!queueIdle(io,q))return abort(17);
                    checked|=1u<<q;
                }
                unsigned b=op(q),len=pages*4096;
                unsigned next=(tail[q]+32)&511;
                if(!io.current() || io.rd(b+4)!=tail[q] || io.rd(b)==next)return abort(10);
                unsigned off=job.sg?sgOffset(id):ucd(id);
                uint64_t pointer=bus(io.base,off);
                auto d=ring(mem,sq(q))+tail[q]/4,c=ring(mem,off);
                unsigned desc[]={0x05000000,0,15,0,unsigned(pointer),unsigned(pointer>>32),
                                 0x80010,0x180001u+unsigned(job.extra!=0)};
                unsigned cmd[32]{};
                cmd[0]=0x4001|(id<<24);cmd[3]=__builtin_bswap32(len);
                auto p=reinterpret_cast<unsigned char *>(cmd);
                p[16]=0x28;p[24]=pages;
                for(unsigned j=0;j<4;j++)p[18+j]=job.lba>>(24-j*8);
                uint64_t destination=job.client?job.client:io.base+CanoePool::offset(id);
                cmd[24]=unsigned(destination);cmd[25]=destination>>32;cmd[27]=job.pages*4096-1;
                if(job.extra){
                    uint64_t dest2=job.client2?job.client2:io.base+CanoePool::offset(job.second);
                    cmd[28]=unsigned(dest2);cmd[29]=unsigned(dest2>>32);
                    cmd[31]=job.extra*4096-1;
                }
                if(job.sg){
                    desc[7]=0x180000u+pages;
                    cmd[27]=4095;
                    if(pages>1){
                        cmd[28]=unsigned(job.sg->pa[1]);cmd[29]=unsigned(job.sg->pa[1]>>32);
                        cmd[31]=4095;
                    }
                    for(unsigned j=2;j<pages;j++){
                        auto prd=c+24+4*j;
                        prd[0]=unsigned(job.sg->pa[j]);prd[1]=unsigned(job.sg->pa[j]>>32);
                        prd[2]=0;prd[3]=4095;
                    }
                }
                for(unsigned j=0;j<8;j++)d[j]=desc[j];
                for(unsigned j=0;j<32;j++)c[j]=cmd[j];
                io.syncData(sq(q)+(tail[q]&~127u),128);io.syncData(off,job.sg?sgStride:128);
                // The UCD sync includes the submission barrier. Clean
                // payloads only at setup and invalidate on completion.
                for(unsigned j=0;j<8;j++)if(d[j]!=desc[j])return abort(7);
                for(unsigned j=0;j<32;j++)if(c[j]!=cmd[j])return abort(8);
                if(!io.current())return abort(10);
                owner[id]=uint8_t(q);
                activeJob[id]={uint8_t(job.pages),uint8_t(job.extra),uint8_t(job.second),
                               job.client!=0,job.sg!=nullptr};
                tail[q]=next;
                if(q<2 && depth[q]<depth[1-q])++pairs;
                if(submitted>live && live)++refills;
                ++depth[q];++submitted;++live;if(q>=2)++polling;
                if(live>peak)peak=live;
                io.wr(b+4,next);
            }
            if(!live)break;
            if(!io.held() || (io.rd(0x20)&~(event|0x400u)))return abort(10);
            bool progress=false;
            for(unsigned q=0;q<rings;q++){
                if(!depth[q] || (lane<2 && lane!=(q&1)))continue;
                unsigned b=op(q),end=io.rd(b+132);
                if(end>=512 || (end&31) || ((end-pos[q])&511)/32>depth[q] ||
                   (io.rd(b+192)&~1u))return abort(11);
                if(end==pos[q])continue;
                if(lane==2 || q>=2)io.wr(b+192,1);
                io.syncData(cq(q),512);
                while(pos[q]!=end){
                    auto e=ring(mem,cq(q))+pos[q]/4;
                    uint64_t addr=(uint64_t(e[1])<<32)|(e[0]&~127u);
                    uint64_t start=extraBus+ringBytes;
                    bool scatter=rings>2 && addr>=start && addr-start<sgStride*CanoePool::staged;
                    bool high=rings>2 && addr>=extraBus+highUcd && addr<extraBus+extraBytes;
                    unsigned id=scatter?unsigned((addr-start)/sgStride):
                        high?CanoePool::staged+unsigned((addr-extraBus-highUcd)/128):
                        addr>=io.base && addr-io.base<4096?tag(unsigned(addr-io.base)):CanoePool::slots;
                    if(id>=CanoePool::slots || owner[id]!=q ||
                       scatter!=activeJob[id].sg || (e[4]&65535))return abort(13);
                    unsigned off=scatter?sgOffset(id):ucd(id);
                    if(addr!=bus(io.base,off))return abort(13);
                    io.syncData(off,128);
                    auto rsp=ring(mem,off)+8;
                    if(rsp[0]!=(0x21|(id<<24)) || rsp[1] || rsp[2] || rsp[3])return abort(13);
                    const auto &job=activeJob[id];
                    if(!job.client)io.syncData(CanoePool::offset(id),job.pages*4096);
                    if(!job.client && job.extra)io.syncData(CanoePool::offset(job.second),job.extra*4096);
                    pos[q]=(pos[q]+32)&511;
                    io.wr(b+128,pos[q]);
                    owner[id]=maxRings;--depth[q];++completed;--live;
                    completedMask|=1u<<q;
                    if(q>=2){--polling;++pollCompleted;}
                    feed.ready(id);
                    progress=true;
                }
            }
            if(progress){
                stalled=0;
                if(lane==2 && (io.rd(0x20)&event))io.wr(0x20,event);
                continue;
            }
            if(waits>=512)return abort(12);
            io.wait(stalled++,polling!=0);++waits;
        }
        return true;
    }
    template<class IO> bool wideRead(IO &io,const CanoePool &pool,unsigned a,unsigned b){
        if(a>=pool.staged || (b>=pool.staged && b!=pool.slots) || a==b || pool.failed ||
           (io.base&(pool.bytes-1)) || io.base<0xbd220000 || io.base>0xc0000000-pool.bytes)return fault(17);
        auto first=pool.job[a];
        auto next=b<pool.slots?pool.job[b]:CanoePool::Job{};
        if(first.client || next.client || first.state!=pool.Active || !allowed(first.lba,first.pages,true) ||
           (b<pool.slots && (next.state!=pool.Active || !allowed(next.lba,next.pages,true))))return fault(17);
        return issue(io,first.lba,first.pages,pool.offset(a),next.lba,next.pages,pool.offset(b),true);
    }
private:
    template<class IO> bool issue(IO &io,unsigned lba,unsigned pages,unsigned off,
                                   unsigned lba2,unsigned pages2,unsigned off2,bool wide){
        if(!drained(io,false))return fault(5);
        const unsigned count=pages2?2:1,bytes=wide?4096:(1+pages+pages2)*4096;
        const unsigned offsets[]={off,off2},lengths[]={pages*4096,pages2*4096};
        auto sync=[&](){
            io.sync(bytes);
            if(wide)for(unsigned q=0;q<count;q++)io.syncData(offsets[q],lengths[q]);
        };
        auto mem=io.mem;
        for(unsigned i=0;i<bytes/4;i++)mem[i]=0;
        unsigned desc[2][8]{},cmd[2][8]{};
        for(unsigned q=0;q<count;q++){
            unsigned len=lengths[q];
            auto d=desc[q],c=cmd[q];
            d[0]=0x05000000;d[2]=15;d[4]=io.base+ucd(q);d[6]=0x80010;d[7]=0x180001;
            c[0]=0x4001|(q<<24);c[3]=__builtin_bswap32(len);
            auto p=reinterpret_cast<unsigned char *>(c);
            p[16]=0x28;p[24]=len/4096;
            for(unsigned j=0;j<4;j++)p[18+j]=(q?lba2:lba)>>(24-j*8);
            auto dst=mem+ucd(q)/4;
            for(unsigned j=0;j<8;j++){
                mem[(sq(q)+pos[q])/4+j]=d[j];dst[j]=c[j];
            }
            dst[24]=io.base+offsets[q];dst[27]=len-1;
        }
        sync();
        if(!drained(io))return fault(6);
        for(unsigned q=0;q<count;q++){
            auto dst=mem+ucd(q)/4;
            for(unsigned j=0;j<8;j++)
                if(mem[(sq(q)+pos[q])/4+j]!=desc[q][j] || dst[j]!=cmd[q][j])return fault(7);
            if(dst[24]!=io.base+offsets[q] || dst[25] || dst[26] ||
               dst[27]!=__builtin_bswap32(cmd[q][3])-1)return fault(8);
        }
        if(!io.arm(count)){io.disarm(count);return fault(9);}
        for(unsigned q=0;q<count;q++)io.wr(op(q)+4,(pos[q]+32)&511);
        pairs+=count==2;
        bool done=false;
        for(unsigned attempt=0;attempt<512;attempt++){
            if(!io.current())return fault(10);
            if(io.rd(0x20)&~(event|0x400u)){io.disarm(count);return fault(10);}
            done=true;
            for(unsigned q=0;q<count;q++){
                unsigned tail=io.rd(op(q)+132);
                if(tail==pos[q])done=false;
                else if(tail!=((pos[q]+32)&511)){io.disarm(count);return fault(11);}
            }
            if(done)break;
            io.wait(attempt);
        }
        if(!io.disarm(count) || !done || !io.held())return fault(12);
        sync();
        for(unsigned q=0;q<count;q++){
            unsigned next=(pos[q]+32)&511,b=op(q);
            auto e=mem+(cq(q)+pos[q])/4,p=mem+ucd(q)/4+8;
            if((e[0]&~127u)!=io.base+ucd(q) || e[1] || (e[4]&65535) ||
               p[0]!=(0x21|(q<<24)) || p[1] || p[2] || p[3] ||
               io.rd(b)!=next || io.rd(b+132)!=next || (io.rd(b+192)&~1u))return fault(13);
            io.wr(b+128,next);io.wr(b+192,1);pos[q]=next;
        }
        if(io.rd(0x20)&event)io.wr(0x20,event);
        if(!drained(io,false))return fault(14);
        completed+=count;
        return true;
    }
};
}
