#include "host.h"
#include <cassert>
using namespace hesufs;
struct Fake {
    alignas(4096) uint8_t data[28*4096];
    unsigned n=0,pages=0,sent=0,fault=0;
    Stage fail=Stage::Fresh;
    Domain acquire(){return {0x60,1,true,true,fail!=Stage::Resources,true,true,0xfffffffff};}
    Snapshot snapshot(){return {0x400,0xd5c7031f,0x10f,0,1,0,1,0,0,0,unsigned(fail==Stage::Inherited),0x400};}
    bool allocate(Region &r,size_t len){
        if(fail==Stage::Buffers && n==2)return false;
        r={data+pages*4096,0x100000000ULL+pages*4096};
        if(n==2){
            if(fault==1)r.iova=0x100000000ULL;
            if(fault==2)r.iova++;
            if(fault==3)r.iova=0x1000000000ULL;
            if(fault==4)r.cpu=data;
        }
        pages+=len/4096;n++;return true;
    }
    bool matches(const Domain &,uint8_t *cpu,uint64_t iova){
        return iova==0x100000000ULL+(cpu-data) && !(fault==5 && cpu==data+22*4096);
    }
    bool sync(Memory &m){
        if(fault==6)m.pool[Transfer].cpu[31*32+20]^=1;
        return fault!=7;
    }
    void release(Region &,size_t len){assert(n);--n;pages-=len/4096;}
    bool checked(Stage s){return s!=fail;}
    bool publishStopped(const Memory &m){
        assert(n==4 && pages==28);
        auto tr=m.pool[Transfer].cpu;
        assert(get32(tr+16)==0x18000 && get32(tr+20)==1);
        assert(get32(tr+24)==0x800400 && get32(tr+28)==0x4800000);
        assert(get32(tr+48)==0 && get32(tr+52)==1);
        assert(get32(tr+31*32+16)==30*3072);
        return fail!=Stage::Publish;
    }
    bool startAndVerifyBoth(const Memory &){return fail!=Stage::StartBoth;}
    Completion nop(const Memory &){sent++;return {0x20,0,0,1,1,1,fail!=Stage::Nop,true,false};}
};
int main(){
    uint32_t regs[193]={};
    const unsigned offsets[]={8,0,0x30,0x18,0x34,0x300,0x60,0x80,0x58,0x78,0x24,0x20};
    const unsigned values[]={0x400,0xd5c7031f,0x10f,0,1,0,1,0,0,0,0,0x400};
    auto read=[&](unsigned off){assert(!(off%4));return regs[off/4];};
    for(unsigned i=0;i<12;i++)regs[offsets[i]/4]=values[i];
    assert(sample(read).inherited());
    for(unsigned i=0;i<12;i++){
        regs[offsets[i]/4]^=1;
        assert(sample(read).mismatch()==(1u<<i));
        regs[offsets[i]/4]^=1;
    }
    for(unsigned i=1;i<=unsigned(Stage::Ready);i++){
        Fake f;Host h;f.fail=Stage(i);
        assert(h.start(f)==(f.fail==Stage::Ready));
        assert(h.stage==f.fail && f.sent==(i>=unsigned(Stage::Nop)));
        assert(!h.start(f));
        if(i<=unsigned(Stage::Buffers))assert(!f.n);
        else assert(f.n==4);
    }
    for(unsigned i=1;i<=7;i++){
        Fake f;Host h;f.fault=i;
        assert(!h.start(f) && h.stage==Stage::Buffers && !f.n && !f.sent && !f.pages);
    }
}
