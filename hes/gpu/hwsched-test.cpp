// Host-only GMU model. Link the same AdrenoHfi.c command writer as the board.
#include <cassert>
#include <cstdio>
#include "hwsched_burst.h"
using namespace HesSched;
enum Scenario { Normal, NoReply, BadEcho, Denied, Truncated, BadSize, Secure,
                NoMap, NoNotify, Failed, Stale, NoScratch, NoEop, NoConsume,
                BadContext, Counter, Legacy, Duplicate, Full, FeatureData, OldFeatureData, HighAddress, SecureRecord, End };
struct Firmware {
    alignas(4096) uint32_t shared[4096]{};
    uint32_t q[1024]{}, s[1024]{};
    AdrenoHfi h{};
    unsigned commands=0, replies=0, start=0, doorbells=0, delays=0;
    Scenario scenario;
    explicit Firmware(Scenario sc): scenario(sc) {
        assert(!AdrenoHfiInitializeStopped(&h,shared,sizeof shared,0x60008000,this,notify));
        shared[16]=shared[17]=shared[28]=shared[29]=1020; // force wrap
    }
    static int notify(void *cookie) { return static_cast<Firmware *>(cookie)->consume(); }
    bool fault() { return scenario==Failed; }
    unsigned version() { return scenario==OldFeatureData ? 0x20040001 : 0x20070001; }
    void delay() { ++delays; }
    bool clear() { return true; }
    void emit(const uint32_t *p,unsigned n) {
        unsigned wr=shared[29];
        assert(wr==shared[28]);
        for (unsigned i=0;i<n;++i) shared[2048+((i+wr)&1023)]=p[i];
        shared[29]=(wr+((n+3)&~3u))&1023;
    }
    unsigned secureCalls=0;
    uint64_t secureAddress=trustedBase;
    bool secureReady=false;
    bool bindSecure(const Report &r,uint64_t &gpu) {
        assert(secureRequest(r));
        ++secureCalls;
        if (!secureReady) return false;
        gpu=secureAddress;
        return true;
    }
    bool allocate(const Report &r,uint64_t &gpu,uint32_t &gmu) {
        assert(r.handle==91 && r.bytes==8192 && r.kind==1 && r.flags==63);
        assert(r.align==(scenario==Legacy ? 0u : 0xc0cu));
        if (scenario==NoMap) return false;
        gpu=scenario==HighAddress ? 0x100000000ull : 0x80000000; gmu=0x62000000;
        if (scenario==Full) shared[16]=(shared[17]+12)&1023;
        return true;
    }
    int consume() {
        if (scenario==NoNotify) return -1;
        unsigned rd=shared[16],wr=shared[17];
        auto w=[&](unsigned i){return shared[1024+((rd+i)&1023)];};
        unsigned tx=w(0),id=tx&255,n=(tx>>8)&255;
        assert(((wr-rd)&1023)==((n+3)&~3u));
        for (unsigned i=n;i<((n+3)&~3u);++i) assert(w(i)==0xfafafafa);
        shared[16]=wr;
        if (scenario==NoReply) return 0;
        if ((tx>>16)&15) {
            assert(start && h.pending_header==start && (tx>>20)==6);
            ++replies;
            if (scenario==Counter) {
                assert(tx==0x61066e && w(1)==0x80036e && w(2)==7 && w(3)==8 && !w(4) && !w(5));
            } else if (scenario==SecureRecord) {
                assert(secureCalls==1 && tx==0x610b14 && w(1)==0x800b14);
                assert(w(2)==0xf0000000 && !w(3) && w(4)==0x1007 && w(5)==5 &&
                       w(6)==91 && w(7)==91 && !w(8) && w(9)==1306624 && !w(10));
            } else {
                assert(tx==0x610b14 && w(1)==(scenario==Legacy ? 0x800a14u : 0x800b14u));
                assert(w(2)==(scenario==HighAddress ? 0u : 0x80000000u) && w(3)==(scenario==HighAddress) && w(4)==63 && w(5)==1 && w(6)==91 &&
                       w(7)==91 && w(8)==0x62000000 && w(9)==8192 && w(10)==(scenario==Legacy ? 0u : 0xc0cu));
            }
            tx=start; id=10;
        } else {
            constexpr unsigned want[]={11,11,14,11,10,128,134};
            assert(commands<7 && want[commands++]==id);
            if (id==11) {
                assert(n==4 && w(1)==(commands==1 ? 1u : commands==2 ? 16u : 29u) && w(2)==1 && !w(3));
            }
            if (id==14) assert(n==2 && !w(1));
            if (id==10) {
                assert(n==1); start=tx;
                if (scenario==Counter) {
                    uint32_t c[]={0x80036e,7,8}; emit(c,3);
                } else {
                    uint32_t m[]={0x800b14,1,0,0,63,1,0,91,0,8192,0xc0c};
                    if (scenario==Legacy) { m[0]=0x800a14; m[1]=0; }
                    if (scenario==BadSize) m[9]=0xffffffff;
                    if (scenario==SecureRecord) {
                        m[4]=0x1007; m[5]=5; m[9]=1306624; m[10]=0;
                        secureReady=true;
                    }
                    if (scenario==Secure) m[4]|=4096;
                    emit(m,scenario==Truncated ? 3 : scenario==Legacy ? 10 : 11);
                }
                return 0;
            }
            if (id==128) assert(n==7 && w(1)==1 && w(2)==32 && w(3)==0x18000 &&
                                 w(4)==0x20000 && w(5)==1 && !w(6));
            if (id==134) {
                assert(n==11 && w(1)==1 && w(2)==0x302000 && w(4)==0x302008 &&
                       !w(3) && !w(5) && !w(6) && !w(7) && w(8)==1 &&
                       w(9)==0x61000000 && w(10)==0x61001000);
                if (scenario==Stale) s[2]=1;
            }
        }
        uint32_t ack[]={0x10400u|id,tx,0,0};
        if (id==11 && (scenario==FeatureData || scenario==OldFeatureData)) ack[2]=1;
        if (scenario==Denied) ack[3]=1;
        if (scenario==BadEcho) ack[1]^=1;
        emit(ack,4);
        return 0;
    }
    bool dispatch(unsigned mask) {
        assert(++doorbells==1 && mask==4 && q[1]==0x61000030 && q[2]==1012 && !q[5] && q[6]==12);
        const unsigned issue[]={0x100b82,1,32,1,0,0,1,0,0x302040,0,16,0xfafafafa};
        for (unsigned i=0;i<12;++i) assert(q[i+12]==issue[i]);
        assert(s[16]==0x703d8003 && s[17]==0x302010 && !s[18] && s[19]==0x5e9a8401);
        if (scenario!=NoConsume) q[5]=12;
        if (scenario!=NoScratch) s[4]=s[19];
        if (scenario!=NoEop) s[2]=1;
        uint32_t event[]={0x485,1,1,1};
        if (scenario==BadContext) event[0]=0x496;
        if (scenario==Duplicate) event[0]=0x10486;
        emit(event,4);
        return true;
    }
};
// kcwJuB captured the START and incoming headers plus the request fields.
// The firmware handle wasn't logged. Use a synthetic one and leave START pending.
static void checkSecureRequest() {
    Firmware f{Normal};
    f.h.pending_header=0x70010a;
    uint32_t request[]={0xd00b14,1,0,0,0x1007,5,0,91,0,1306624,0};
    f.emit(request,11);
    Report r{};
    r.step=5; r.acks=4; r.services=7;
    auto before=f.shared[28], wr=f.shared[17];
    assert(receive(f.h,r,f.version())==MemoryRequest);
    assert(r.rx==request[0] && r.kind==5 && r.flags==0x1007 && r.bytes==1306624 && !r.align);
    assert(service(f.h,f,r,MemoryRequest)==MemoryRequest);
    assert(f.secureCalls==1);
    f.secureReady=true; f.secureAddress=0x100000000ull;
    assert(service(f.h,f,r,MemoryRequest)==MemoryRequest);
    assert(f.secureCalls==2);
    assert(f.shared[28]==before && f.shared[17]==wr && f.h.pending_header==0x70010a);
    assert(r.services==7 && !f.replies && !f.doorbells);
}
// Real GQXOkr retire packets have 15 words and occupy 16 with padding.
struct BurstModel : Firmware {
    enum FaultMode { Good, Missing9, Drop9, Wrong9, BadRead, BadWrite, NoKick, OldWrite, SkipWrap, Late, Stop };
    FaultMode mode;
    unsigned submitted=1;
    explicit BurstModel(FaultMode test):Firmware(SecureRecord),mode(test) {}
    bool dispatch(unsigned mask) {
        assert(mask==4 && q[5]==(submitted*12)%1012);
        ++doorbells;
        if (mode==NoKick) return false;
        unsigned pos=q[5], count=0;
        while (pos!=q[6]) {
            unsigned t=++submitted;
            assert(t<=96 && ++count<=16);
            const unsigned ib=16+4*(t-1);
            unsigned want[]={(t<<20)+0xb82,1,32,t,0,0,1,0,0x302000+ib*4,0,16,0xfafafafa};
            for (unsigned v:want) {
                assert(q[12+pos]==v);
                pos=(pos+1)%1012;
            }
            assert(s[ib]==0x703d8003 && !s[ib+2] && s[ib+3]==0x5e9a8400+t);
            assert(s[ib+1]==0x302800+t*4 && !s[512+t]);
            if (!(mode==Missing9 && t==9) && !(mode==SkipWrap && t==85)) s[512+t]=s[ib+3];
            if (mode==OldWrite && t==96) s[4]=0;
            s[2]=t;
            if (mode==Drop9 && t==9) continue;
            unsigned wr=shared[29];
            for (unsigned j=0;j<16;j++) shared[2048+((wr+j)%1024)]=0;
            shared[2048+wr]=(t<<20)|0xf85;
            shared[2048+(wr+1)%1024]=1;
            shared[2048+(wr+2)%1024]=(mode==Wrong9 && t==9) ? 8 : t;
            shared[2048+(wr+3)%1024]=1;
            shared[29]=(wr+16)%1024;
        }
        assert(count && (submitted>9 || count==1));
        q[5]=mode==BadRead ? 1012 : pos;
        if (mode==BadWrite) q[6]=0;
        return true;
    }
    void delay() {
        if (mode==Late && doorbells==1 && !delays) {
            const unsigned ack[]={0x1600f85,1,1,1,0,0,0,0,0,0,0,0,0,0,1};
            emit(ack,15);
        }
        ++delays;
    }
};
static void checkBursts() {
    using B=BurstModel;
    constexpr Result expected[]={Ack,Incomplete,Incomplete,Unexpected,Invalid,Invalid,
                                 Transport,Incomplete,Incomplete,Ack};
    static_assert(sizeof expected/sizeof *expected==B::Stop);
    for (unsigned i=0;i<B::Stop;i++) {
        B f{B::FaultMode(i)};
        Report r{}; Burst b{};
        Job job{f.q,f.s,0x61000000,0x302000,0x61001000,0x2000000018000ull};
        assert(probe(f.h,f,r)==Ack);
        assert(testJob(f.h,static_cast<Firmware &>(f),r,job)==Ack);
        if (i==B::Late) { r.retired=0; f.delays=0; }
        auto rc=continueJobs(f.h,f,r,job,b);
        assert(rc==expected[i]);
        if (rc==Ack) assert(b.posted==96 && b.verified==96 && !b.firstBad && b.wr==140 &&
            r.consumed==140 && r.retired==96 && r.eop==96 && r.scratch==0x5e9a8460);
        if (i==B::Missing9 || i==B::Drop9 || i==B::Wrong9)
            assert(b.posted==9 && b.verified==8 && f.submitted==9);
        if (i==B::Missing9) assert(b.firstBad==9);
        if (i==B::OldWrite) assert(b.firstBad==1);
        if (i==B::SkipWrap) assert(b.firstBad==85);
        assert(continueJobs(f.h,f,r,job,b)==Invalid);
    }
    std::printf("HWSCHED burst: %u cases passed, 96 jobs and both wraps checked\n",unsigned(B::Stop));
}
#include "hwsched-render-test.inc"
#include "hwsched-vm-test.inc"
#include "hwsched-globals-test.inc"
int main() {
    GlobalTest::test();
    checkContextBad();
    VmTest::test();
    checkRender();
    checkSecureRequest();
    checkBursts();
    uint32_t pages[7*1024];
    for (auto &word:pages) word=0xfeedface;
    assert(!prepareVrb(pages,sizeof pages-4) && pages[0]==0xfeedface);
    assert(prepareVrb(pages,sizeof pages) && vrbVA==0x61002000);
    assert(pages[2048]==1024 && pages[2050]==0x61003000);
    assert(pages[3073]==0x40000001 && pages[3075]==16384 && pages[3080]==0x61003000);
    assert(!pages[3074] && !pages[3082] && pages[3083]==1 && !pages[7167]);
    constexpr Result expected[]={Ack,Timeout,Unexpected,Rejected,BadPacket,MemoryRequest,MemoryRequest,
        MemoryRequest,Transport,Fault,Invalid,Incomplete,Incomplete,Incomplete,Fault,Ack,Ack,Unexpected,NoSpace,
        Ack,Rejected,Ack,Ack};
    static_assert(sizeof expected/sizeof *expected==End);
    for (unsigned i=0;i<End;++i) {
        Firmware f{Scenario(i)};
        Report r{};
        Result rc=probe(f.h,f,r);
        if (rc==Ack) {
            assert(r.acks==5 && r.services==1 && f.replies==1);
            rc=testJob(f.h,f,r,{f.q,f.s,0x61000000,0x302000,0x61001000,0x2000000018000ull});
        }
        if (rc!=expected[i]) std::fprintf(stderr,"case %u got %u expected %u\n",i,rc,expected[i]);
        assert(rc==expected[i]);
        if (rc==Ack) assert(r.retired==1 && r.acks==7 && f.doorbells==1);
        if (rc==Timeout || rc==Incomplete) assert(f.delays>=10000);
    }
    std::printf("HWSCHED model: %u cases and kcwJuB secure request replay passed\n",unsigned(End));
}
