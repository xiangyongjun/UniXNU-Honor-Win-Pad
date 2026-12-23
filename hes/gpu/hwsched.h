// SPDX-License-Identifier: MIT
// Gen8 HFI cold-boot probe. Single owner, little-endian arm64. Keep all
// shared memory pinned until a separate shutdown has established quiescence.
#pragma once
#include "AdrenoHfi.h"

namespace HesSched {
enum Result : unsigned {
    Ack, Waiting, MemoryRequest, CounterRequest, PlatformRequest, BadPacket,
    Unexpected, Rejected, Transport, Fault, Timeout, NoSpace, Invalid, Incomplete
};
struct Report {
    unsigned step, acks, tx, rx, data, status, kind, flags, bytes, align;
    unsigned services, handle, group, countable, scratch, eop, consumed, retired;
    unsigned badCode, badContext, badTs, badKey, badValue;
};
// Gen8 hfi_context_bad_cmd, followed by packed u16 type/u16 dwords
// sections. The caller has verified the complete packet, including wrap.
template<class Word>
inline Result contextBad(Report &r,unsigned n,Word word) {
    if (n<9) return Fault;
    r.badCode=word(8); r.badContext=word(2); r.badTs=word(4);
    r.badKey=r.badValue=0;
    for (unsigned i=9;i<n;) {
        const unsigned section=word(i++), len=section>>16;
        if ((len&1) || len>n-i) break;
        if ((section&65535)==1) {
            for (unsigned k=i;k<i+len;k+=2) {
                const unsigned key=word(k), value=word(k+1);
                if (key && key<=29 && value) {
                    r.badKey=key; r.badValue=value;
                    return Fault;
                }
            }
        }
        i+=len;
    }
    return Fault;
}
inline void publish() { __asm__ volatile("dsb oshst" ::: "memory"); }
inline void acquire() { __asm__ volatile("dmb oshld" ::: "memory"); }

// Keep the wire address 64-bit even when the selected TSB window is below 4 GiB.
constexpr uint64_t trustedBase=0xf0000000ull, trustedBytes=0x10000000ull;
constexpr uint32_t cswBytes=0x13f000;
inline bool secureRequest(const Report &r) {
    return r.kind==5 && r.flags==0x1007 && r.bytes==cswBytes && r.handle && !r.align;
}

// One private mapping: queue, DCVS page, VRB, then 16 KiB of trace data.
constexpr uint32_t queueVA=0x61000000u, vrbVA=queueVA+8192, traceVA=vrbVA+4096;
constexpr unsigned sharedBytes=7*4096;
inline bool prepareVrb(volatile uint32_t *base, unsigned bytes) {
    if (!base || bytes!=sharedBytes) return false;
    for (unsigned i=0;i<bytes/4;++i) base[i]=0;
    auto vrb=base+(vrbVA-queueVA)/4;
    auto trace=base+(traceVA-queueVA)/4;
    vrb[0]=1024; vrb[2]=traceVA;
    // DROP mode. Leave threshold and timer zero as this probe has no
    // persistent trace reader. Do not solicit trace IRQs after the test.
    trace[1]=0x40000001; trace[3]=16384; trace[8]=traceVA; trace[11]=1;
    __asm__ volatile("dsb sy" ::: "memory");
    return vrb[0]==1024 && vrb[2]==traceVA && trace[1]==0x40000001 &&
        trace[3]==16384 && trace[8]==traceVA && trace[11]==1;
}

// AdrenoHfiPoll discards unmatched packets. START can have inbound service
// requests before its ACK, so inspect the head here with an exclusive reader.
inline Result receive(AdrenoHfi &h, Report &r, unsigned version) {
    volatile uint32_t *m = h.shared;
    if (!m || h.poisoned || !h.pending_header) return Transport;
    volatile uint32_t *q = m + 18;
    unsigned rd = q[10], wr = q[11];
    acquire();
    if (m[0] || m[1]!=168 || m[2]!=6 || m[3]!=12 || m[4]!=3 || m[5]!=3 ||
        q[0]!=1 || q[1]!=h.iova+8192 || q[2]!=0xa01 || q[3]!=1024 || q[4] ||
        rd>=1024 || wr>=1024 || ((rd|wr)&3)) return BadPacket;
    if (rd==wr) { q[8]=1; publish(); return Waiting; }
    auto word = [&](unsigned i) { return m[2048+((rd+i)&1023)]; };
    r.rx=word(0);
    unsigned n=(r.rx>>8)&255, padded=(n+3)&~3u, id=r.rx&255, type=(r.rx>>16)&15;
    if (!n || padded>((wr-rd)&1023)) return BadPacket;
    if (!type && id==150) return contextBad(r,n,word);
    if (!type && (h.pending_header&255)==10) {
        // Leave request in place until the service has produced a valid answer.
        if (id==110) {
            if (n!=3) return BadPacket;
            r.group=word(1); r.countable=word(2);
            return CounterRequest;
        }
        if (id==200) return PlatformRequest;
        if (id!=20) return Unexpected;
        if (n!=10 && n!=11) return BadPacket;
        if (word(1)!=n-10 || !word(9)) return BadPacket;
        if (word(2) || word(3) || word(6) || word(8)) return Unexpected;
        r.handle=word(7);
        r.flags=word(4); r.kind=word(5); r.bytes=word(9);
        r.align=n==11 ? word(10) : 0;
        return MemoryRequest;
    }
    if (type!=1 || id!=(h.pending_header&255)) return Unexpected;
    if (n!=3 && n!=4) return BadPacket;
    if ((word(1)^h.pending_header)&~(1u<<19)) return Unexpected;
    r.data=word(2); r.status=n==4 ? word(3) : 0;
    bool featureValue=id==11 && ((version>>16)&0xfff)>4 && n==4;
    // Gen8 unregister uses results[2] as a return value (KGSL
    // check_ack_failure uses ~0u). Keep all negative results fatal and
    // restrict this interpretation to the tested 7.x three-word reply.
    bool unregisterValue=id==129 && ((version>>16)&0xfff)==7 && n==3;
    if (r.status || ((featureValue || unregisterValue) ? (r.data>>31) : r.data)) return Rejected;
    __asm__ volatile("dmb osh" ::: "memory");
    q[10]=(rd+padded)&1023; publish();
    h.pending_header=0;
    ++r.acks;
    return Ack;
}

// Service replies are ACKs on the command ring. They carry their own sequence,
// but must never replace the outstanding START header.
template<class Port>
Result service(AdrenoHfi &h, Port &port, Report &r, Result request) {
    uint32_t packet[12]={0,r.rx};
    unsigned words=0;
    if (r.services>=48) return NoSpace;
    if (request==CounterRequest) {
        words=6; packet[2]=r.group; packet[3]=r.countable;
        // KGSL advertises zero offsets for unavailable performance counters.
    } else if (request==MemoryRequest) {
        uint64_t gpu=0;
        uint32_t gmu=0;
        unsigned k=r.kind;
        if (k==5 || (r.flags&0x1000)) {
            if (!secureRequest(r) || !port.bindSecure(r,gpu) || gpu!=trustedBase)
                return MemoryRequest;
        } else if (!(k<=4 || (k>=7 && k<=10) || (k>=14 && k<=18) || k==22 || k==24 || k==25 || k==27) ||
            !(r.flags&9) || (r.flags&~0x37fu) || !r.bytes || r.bytes>0x200000 ||
            r.align>>16 || (r.align&255)>21 || (r.align>>8)>21 ||
            !port.allocate(r,gpu,gmu)) return MemoryRequest;
        if (bool(gpu)!=bool(r.flags&1) || bool(gmu)!=bool(r.flags&8) ||
            ((gpu|gmu)&((1u<<(r.align&255))-1))) return Invalid;
        words=11; packet[2]=uint32_t(gpu); packet[3]=uint32_t(gpu>>32);
        packet[4]=r.flags; packet[5]=k;
        packet[6]=packet[7]=r.handle; packet[8]=gmu; packet[9]=r.bytes; packet[10]=r.align;
    } else return request;
    volatile uint32_t *q=h.shared+6, *m=h.shared+18;
    unsigned rd=q[10],wr=q[11],in=m[10], padded=(words+3)&~3u;
    acquire();
    if (rd>=1024 || wr>=1024 || in>=1024 || ((rd|wr|in)&3) ||
        q[0]!=1 || q[1]!=h.iova+4096 || q[2]!=0xa00 || q[3]!=1024 || q[4] ||
        h.shared[2048+in]!=r.rx) return BadPacket;
    if (((rd-wr-1)&1023)<padded) return NoSpace;
    h.sequence=(h.sequence+1)%4095;
    packet[0]=(h.sequence<<20)|0x10000|(words<<8)|(r.rx&255);
    for (unsigned i=0;i<padded;++i)
        h.shared[1024+((wr+i)&1023)]=i<words ? packet[i] : 0xfafafafa;
    __asm__ volatile("dmb osh" ::: "memory");
    m[10]=(in+((((r.rx>>8)&255)+3)&~3u))&1023;
    publish(); q[11]=(wr+padded)&1023; publish();
    ++r.services;
    return h.notify(h.cookie) ? Transport : Waiting;
}

template<class Port>
Result command(AdrenoHfi &h, Port &port, Report &r, unsigned id, const uint32_t *payload, unsigned words) {
    r.tx=r.rx=r.data=r.status=0;
    if (port.fault()) return Fault;
    r.status=AdrenoHfiSend(&h,id,payload,words,&r.tx);
    if (r.status) return Transport;
    for (unsigned poll=0;poll<10000;++poll) {
        if (port.fault()) return Fault;
        Result rc=receive(h,r,port.version());
        if (rc==MemoryRequest || rc==CounterRequest) rc=service(h,port,r,rc);
        if (rc==Waiting) { port.delay(); continue; }
        if (rc!=Ack) return rc;
        if (port.fault() || !port.clear()) return Fault;
        return Ack;
    }
    return Timeout;
}

template<class Port>
Result probe(AdrenoHfi &h, Port &port, Report &r) {
    constexpr unsigned ids[]={11,11,14,11,10};
    constexpr uint32_t payload[][3]={{1,1,0},{16,1,0},{0},{29,1,0},{0}};
    constexpr unsigned sizes[]={3,3,1,3,0};
    r={};
    for (unsigned i=0;i<5;++i) {
        r.step=i+1;
        Result rc=command(h,port,r,ids[i],payload[i],sizes[i]);
        if (rc!=Ack) return rc;
    }
    return Ack;
}

// A single, new non-LPAC context with no sync objects, no preemption and
// exactly one IB. Both pages are private WC mappings, retained for this boot.
struct Job {
    volatile uint32_t *queue, *scratch;
    uint32_t queueVA, scratchVA, profileVA;
    uint64_t ttbr;
};
inline Result checkEvents(AdrenoHfi &h, Report &r, unsigned posted=1) {
    volatile uint32_t *q=h.shared+18;
    unsigned rd=q[10], wr=q[11];
    acquire();
    if (rd>=1024 || wr>=1024 || ((rd|wr)&3)) return BadPacket;
    while (rd!=wr) {
        auto word=[&](unsigned i) { return h.shared[2048+((rd+i)&1023)]; };
        r.rx=word(0);
        unsigned n=(r.rx>>8)&255, pad=(n+3)&~3u;
        if (!n || pad>((wr-rd)&1023)) return BadPacket;
        if ((r.rx&255)==150) return contextBad(r,n,word);
        if ((r.rx&255)==100) return Fault;
        if ((r.rx&0xf00ff)!=133 || n<4 || word(1)!=1 || word(2)!=r.retired+1 || r.retired>=posted)
            return Unexpected;
        r.data=word(3);
        if (r.data>1) return Rejected;
        ++r.retired;
        rd=(rd+pad)&1023;
        __asm__ volatile("dmb osh" ::: "memory");
        q[10]=rd; publish();
    }
    return Ack;
}
template<class Port>
Result testJob(AdrenoHfi &h, Port &port, Report &r, const Job &job) {
    auto q=job.queue, s=job.scratch;
    unsigned va=job.scratchVA;
    if (!q || !s || q==s || !va || !job.queueVA || !job.profileVA ||
        job.queueVA==job.profileVA || ((va|job.queueVA|job.profileVA)&4095) ||
        !(job.ttbr&0xfffffffff000ull) || (job.ttbr&4095) || !(job.ttbr>>48)) return Invalid;
    constexpr uint32_t magic=0x5e9a8401, id=1, ts=1, notify=32;
    constexpr unsigned header=12, size=1024-header;
    for (unsigned i=0;i<1024;++i) q[i]=0;
    q[1]=job.queueVA+header*4; q[2]=size;
    s[0]=0; s[2]=0; s[4]=0;
    s[16]=0x703d8003; s[17]=va+16; s[18]=0; s[19]=magic;
    publish();
    r.step=9;
    uint32_t reg[]={id,notify,uint32_t(job.ttbr),uint32_t(job.ttbr>>32),id,0};
    Result rc=command(h,port,r,128,reg,6);
    if (rc!=Ack) return rc;
    r.step=10;
    uint32_t ptr[]={id,va,0,va+8,0,0,0,1,job.queueVA,job.profileVA};
    rc=command(h,port,r,134,ptr,10);
    if (rc!=Ack) return rc;
    r.step=11;
    acquire();
    if (q[0] || q[1]!=job.queueVA+48 || q[2]!=size || q[4] || q[5] || q[6] ||
        s[2] || s[4]) return Invalid;
    // H2F_MSG_ISSUE_CMD, seq=1, 8 dwords + one 12-byte hfi_issue_ib.
    const uint32_t issue[]={0x00100b82,id,notify,ts,0,0,1,0,va+64,0,16,0xfafafafa};
    for (unsigned i=0;i<12;++i) q[header+i]=issue[i];
    publish(); q[6]=12; publish();
    if (!port.dispatch(1u<<2)) return Transport;
    for (unsigned i=0;i<10000;++i) {
        if (port.fault()) return Fault;
        rc=checkEvents(h,r);
        if (rc!=Ack) return rc;
        r.consumed=q[5]; r.eop=s[2]; acquire(); r.scratch=s[4];
        if ((r.consumed && r.consumed!=12) || (r.eop && r.eop!=ts)) return Invalid;
        if (r.consumed==12 && r.eop==ts && r.scratch==magic) return Ack;
        port.delay();
    }
    return Incomplete;
}
} // namespace HesSched
