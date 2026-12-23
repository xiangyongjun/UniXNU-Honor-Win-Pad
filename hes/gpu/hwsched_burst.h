// SPDX-License-Identifier: MIT
// Continue the proven first job on the same cold-boot context. Each IB and
// result word remains private until reboot. No user buffers or new mappings.
#pragma once
#include "hwsched.h"
namespace HesSched {
constexpr unsigned burstCount=96, queueWords=1012, packetWords=12;
constexpr unsigned ibAt(unsigned ts) { return 16+4*(ts-1); }
constexpr unsigned outputAt(unsigned ts) { return ts==1 ? 4 : 512+ts; }
constexpr unsigned proof(unsigned ts) { return 0x5e9a8400u+ts; }
constexpr unsigned cursor(unsigned ts) { return ts*packetWords%queueWords; }
static_assert(ibAt(burstCount)+4<=512 && outputAt(burstCount)<1024);
struct Burst {
    unsigned posted, verified, firstBad, wr;
};
template<class Port>
Result continueJobs(AdrenoHfi &h,Port &port,Report &r,const Job &job,Burst &b) {
    auto q=job.queue, s=job.scratch;
    if (!q || !s || b.posted || r.step!=11 || r.eop!=1 || r.consumed!=12 ||
        r.scratch!=proof(1) || job.scratchVA>0xfffff000u) return Invalid;
    b.posted=b.verified=1; b.wr=12;
    // Wait for the first retire notification, which may lag EOP. Issue
    // through timestamp 9 individually, then in batches of up to 16.
    for (;;) {
        unsigned poll=0;
        for (;poll<10000;++poll) {
            if (port.fault()) return Fault;
            auto rc=checkEvents(h,r,b.posted);
            if (rc!=Ack) return rc;
            r.consumed=q[5]; r.eop=s[2]; acquire();
            if (q[0] || q[1]!=job.queueVA+48 || q[2]!=queueWords || q[4] ||
                q[6]!=b.wr || r.consumed>=queueWords || (r.consumed&3) ||
                r.eop<b.verified || r.eop>b.posted) return Invalid;
            r.scratch=s[outputAt(b.posted)];
            if (r.consumed==b.wr && r.eop==b.posted && r.retired==b.posted) {
                for (unsigned t=1;t<=b.posted;++t) {
                    if (s[outputAt(t)]!=proof(t)) { b.firstBad=t; return Incomplete; }
                }
                b.verified=b.posted;
                break;
            }
            port.delay();
        }
        if (poll==10000) {
            for (unsigned t=1;t<=b.posted;++t)
                if (s[outputAt(t)]!=proof(t)) { b.firstBad=t; break; }
            return Incomplete;
        }
        if (b.verified==burstCount) return Ack;
        const unsigned end=b.verified<9 ? b.verified+1 :
            b.verified+16<burstCount ? b.verified+16 : burstCount;
        if (packetWords*(end-b.verified)>=queueWords) return NoSpace;
        unsigned wr=b.wr;
        for (unsigned t=b.verified+1;t<=end;++t) {
            const unsigned ib=ibAt(t), out=outputAt(t);
            s[out]=0;
            s[ib]=0x703d8003; s[ib+1]=job.scratchVA+4*out;
            s[ib+2]=0; s[ib+3]=proof(t);
            const unsigned cmd[]={(t<<20)|0xb82u,1,32,t,0,0,1,0,
                job.scratchVA+4*ib,0,16,0xfafafafa};
            static_assert(sizeof cmd==packetWords*4);
            for (auto word:cmd) {
                q[12+wr]=word;
                wr=(wr+1)%queueWords;
            }
        }
        if (port.fault()) return Fault;
        publish(); q[6]=wr; publish();
        b.wr=wr; b.posted=end;
        if (!port.dispatch(1u<<2)) return Transport;
    }
}
} // namespace HesSched
