// SPDX-License-Identifier: MIT
#pragma once
#include "hwsched.h"

namespace HesSched {
constexpr uint32_t indirectVA=queueVA+sharedBytes;
constexpr unsigned maxIBs=160, inlineIBs=(1024-32)/12;
static_assert(maxIBs*12<=4096 && 8+inlineIBs*3<=255,"issue packet size");

// Single producer under the native submission lock. One job in flight, one
// firmware context. No page, timestamp or descriptor reuse after an error.
struct Render {
    Job job{};
    Report events{};
    volatile uint32_t *indirect=nullptr;
    unsigned cursor=0, ts=0, seq=0, stage=0;
    bool active=false;
    static constexpr unsigned size=1012;
    bool intact() const {
        auto q=job.queue;
        return !q[0] && q[1]==queueVA+48 && q[2]==size && !q[4] &&
            q[6]==cursor && cursor<size && !(cursor&3);
    }
    template<class Port>
    Result drain(AdrenoHfi &h,Port &p) {
        if (!active || h.poisoned || !h.shared || h.pending_header) return Invalid;
        for (unsigned i=0;i<5000;++i) {
            const bool fault=p.fault();
            auto rc=checkEvents(h,events,ts);
            events.consumed=job.queue[5]; events.eop=job.scratch[2]; acquire();
            if (fault) return Fault;
            if (rc!=Ack) return rc;
            if (!intact() || events.consumed>=size || (events.consumed&3) ||
                events.eop>ts || ts-events.eop>1) return Invalid;
            if (events.retired==ts && events.consumed==cursor && events.eop==ts)
                return p.clear() && !p.fault() && p.valid(job.ttbr) ? Ack : Fault;
            p.delay();
        }
        return Timeout;
    }
    template<class Port>
    Result adopt(AdrenoHfi &h,Port &p,Job j,Report r,volatile uint32_t *big) {
        stage=1;
        if (active || !j.queue || !j.scratch || !big || j.queueVA!=queueVA ||
            j.profileVA!=queueVA+4096 || r.retired>1 || r.step!=11) return Invalid;
        job=j; events=r; indirect=big;
        cursor=12; ts=seq=1; active=true;
        auto rc=drain(h,p);
        if (rc!=Ack) return rc;
        return j.scratch[4]==0x5e9a8401 ? Ack : Invalid;
    }
    template<class Port>
    Result switchTo(AdrenoHfi &h,Port &p,uint64_t table) {
        stage=2;
        if (h.poisoned || !job.queue || !(table>>48) || (table&4095) ||
            !(table&0xfffffffff000ull) || !p.valid(job.ttbr)) return Invalid;
        if (active) {
            auto rc=drain(h,p);
            if (rc!=Ack) return rc;
            stage=3;
            uint32_t unreg[]={1,ts};
            rc=command(h,p,events,129,unreg,2);
            if (rc!=Ack) return rc;
            active=false;
        }
        stage=4;
        if (!p.idle() || !p.valid(job.ttbr)) return Fault;
        if (table!=job.ttbr && !p.change(table)) return Fault;
        if (!p.valid(table)) return Fault;
        job.ttbr=table;
        return Ack;
    }
    template<class Port>
    Result start(AdrenoHfi &h,Port &p) {
        stage=5;
        if (active || h.poisoned || !p.valid(job.ttbr)) return Invalid;
        auto q=job.queue;
        // Only the queue and profile page belong to this context.
        for (unsigned i=0;i<2048;++i) q[i]=0;
        q[1]=queueVA+48; q[2]=size;
        job.scratch[0]=0; job.scratch[2]=0;
        cursor=ts=0; events={}; publish();
        uint32_t reg[]={1,32,uint32_t(job.ttbr),uint32_t(job.ttbr>>32),1,0};
        auto rc=command(h,p,events,128,reg,6);
        if (rc!=Ack) return rc;
        stage=6;
        unsigned va=job.scratchVA;
        uint32_t ptr[]={1,va,0,va+8,0,0,0,1,queueVA,queueVA+4096};
        rc=command(h,p,events,134,ptr,10);
        if (rc==Ack) active=true;
        return rc;
    }
    template<class Port>
    Result submit(AdrenoHfi &h,Port &p,const uint32_t *words,unsigned count,
                  uint32_t header,bool reset,unsigned trace=0,const unsigned *cuts=nullptr) {
        stage=7;
        if (!job.queue || !words || !count || count>maxIBs*4 || (count&3) ||
            !header || h.poisoned || h.pending_header || !h.shared) return Invalid;
        for (unsigned i=0;i<count;i+=4) {
            if (words[i]!=header || (words[i+1]&3) || !(words[i+1]|words[i+2]) ||
                !words[i+3] || words[i+3]>0xfffff) return Invalid;
        }
        if (reset && active) {
            auto rc=switchTo(h,p,job.ttbr);
            if (rc!=Ack) return rc;
        }
        if (!active) {
            auto rc=start(h,p);
            if (rc!=Ack) return rc;
        }
        stage=8;
        auto rc=drain(h,p);
        if (rc!=Ack) return rc;
        if (ts==0xffffffffu) return NoSpace;
        // Boot diagnostics only. Use the same shared scratch page as testJob,
        // separate from timestamps, the boot proof and the VM NOP at +0xf00.
        if(trace && (count!=4 || !job.scratchVA || (job.scratchVA&4095))) return Invalid;
        const uint64_t base=(uint64_t(words[2])<<32)|words[1];
        if(cuts) {
            if(trace!=4 || base+4ull*words[3]<base)return Invalid;
            unsigned prev=0;
            for(unsigned i=0;i<5;++i) {
                if(cuts[i]<=prev || cuts[i]>=words[3])return Invalid;
                prev=cuts[i];
            }
        }
        unsigned ibs=cuts?13:trace?3:count/4;
        bool big=ibs>inlineIBs;
        unsigned n=8+(big?0:3*ibs), pad=(n+3)&~3u;
        auto put=[&](unsigned i,uint32_t v){ job.queue[12+(cursor+i)%size]=v; };
        ++ts; seq=(seq+1)&4095;
        put(0,(seq<<20)|(n<<8)|130); put(1,1); put(2,32|(big?512:0)); put(3,ts);
        put(4,0); put(5,0); put(6,ibs); put(7,big?indirectVA:0);
        if(trace) {
            for(unsigned side=0;side<2;++side) {
                const unsigned off=32+16*side, desc=8+3*(ibs-1)*side;
                auto s=job.scratch;
                s[8+side]=0;
                // OPD2513 emitFramedFence selects plain BR after the draw.
                // Test that transition only in f=4 POST. No firmware fence or IRQ changes.
                unsigned pos=off;
                if(side && trace==4) {
                    s[pos++]=0x70970001; // CP_THREAD_CONTROL, one word
                    s[pos++]=1;          // BR without CONCURRENT_BIN_DISABLE
                }
                s[pos++]=0x703d8003; s[pos++]=job.scratchVA+32+4*side;
                s[pos++]=0; s[pos++]=trace;
                put(desc,job.scratchVA+4*off); put(desc+1,0); put(desc+2,4*(pos-off));
            }
            // Interleave independent writes with slices of the original, held IB.
            // No copy of user commands into the kernel scratch page.
            unsigned begin=0;
            auto s=job.scratch;
            for(unsigned i=0;i<5;++i)s[10+i]=0;
            for(unsigned i=0;i<(cuts?6u:1u);++i) {
                const unsigned end=cuts && i<5?cuts[i]:words[3],d=11+6*i;
                const uint64_t va=base+4ull*begin;
                put(d,uint32_t(va)); put(d+1,uint32_t(va>>32)); put(d+2,4*(end-begin));
                begin=end;
                if(cuts && i<5) {
                    unsigned off=64+4*i;
                    s[off]=0x703d8003; s[off+1]=job.scratchVA+4*(10+i);
                    s[off+2]=0; s[off+3]=i+1;
                    put(d+3,job.scratchVA+4*off); put(d+4,0); put(d+5,16);
                }
            }
        } else for (unsigned i=0;i<ibs;++i) for (unsigned k=0;k<3;++k) {
            uint32_t v=words[4*i+1+k];
            if (k==2) v*=4;
            if (big) indirect[3*i+k]=v;
            else put(8+3*i+k,v);
        }
        for (unsigned i=n;i<pad;++i) put(i,0xfafafafa);
        stage=9;
        cursor=(cursor+pad)%size;
        // A timed-out issue must not inherit SET_CONTEXT_POINTERS' ACK.
        events.rx=events.data=events.status=0;
        publish(); job.queue[6]=cursor; publish();
        if (!p.dispatch(4)) return Transport;
        stage=10;
        return drain(h,p);
    }
};
}
