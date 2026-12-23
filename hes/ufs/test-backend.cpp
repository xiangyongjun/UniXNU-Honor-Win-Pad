#include "backend.h"
#include "slot_zero.h"
#include "mock-controller.h"
#include "mock-mapping.h"
struct Platform : Bus, Ops {
    Aperture window;
    unsigned injected=0, submits=0;
    void inject(unsigned kind) {
        if (kind<=4) fault=kind;
        else if (kind<=12) {
            const unsigned offsets[]={0x50,0x54,0x70,0x74,0x58,0x78,0x60,0x80};
            regs[offsets[kind-5]/4]^=1;
        } else if(kind==13) regs[8]|=0x1000;
    }
    unsigned step = 0, breakAt = 0;
    bool hit() { return ++step != breakAt; }
    Domain acquireDomain() { return {0x60, 1, true, true, true, true, true, 0xfffffffff}; }
    bool leaseWindow(Domain d, size_t length) { return window.attach(0x100000000ULL, length, d); }
    uint64_t reserveIova(size_t len) { return window.reserveIova(len); }
    void freeIova(uint64_t addr, size_t len) { assert(window.freeIova(addr, len)); }
    bool resetDevice(bool active) {
        assert(step == (active ? 0 : 6));
        return hit();
    }
    bool waitUs(unsigned delay) {
        assert(delay == (step == 3 ? 200 : step == 5 ? 1000 : 10));
        return hit();
    }
    bool irqDisabled() { return true; }
    bool resetHost(bool active) {
        assert(step == (active ? 2 : 4));
        return hit();
    }
    bool phyPowered() { return step == 6; }
    bool platformStep(Stage s) {
        if (s == Stage::QmpPower)
            assert(step == 6);
        if (s == Stage::CalibrateHce) {
            assert(step == 8);
            regs[13] = 1;
        }
        return true;
    }
    Completion submitNop(const Memory &m) {return issueBootstrapNop(*this,m);}
    NopEvents exchangeSlotZero(const Memory &m) {
        ++submits;
        assert(writes == 8 && live == 28 && read(0x80) == 1 && read(0x60) == 1);
        assert(m.pool[Management].iova == 0x100018000ULL);
        if(injected==14) {regs[0x58/4]=1;return {};}
        inject(injected);
        put32(m.pool[Transfer].cpu+8,0);
        m.pool[Management].cpu[512]=0x20;
        return {1,1,1,true,true,false};
    }
};
// Run the complete bootstrap with synthetic DMA visible only at the
// completion fence, so an early response read cannot pass the happy case.
struct Integrated : Platform {
    SlotZero slot;
    unsigned scenario=0,fences=0,postNop=0;
    bool platformStep(Stage s){
        if(s==Stage::DeviceInit || s==Stage::Descriptors || s==Stage::RefClock)++postNop;
        return Platform::platformStep(s);
    }
    const Memory *request=nullptr;
    bool configureInterrupts(){
        regs[8]=scenario==1?0x400:0;
        regs[9]=1;
        return true;
    }
    Completion submitNop(const Memory &m){return issueBootstrapNop(*this,m);}
    NopEvents exchangeSlotZero(const Memory &m){
        request=&m;
        return slot.exchange(*this,m);
    }
    uint64_t slotCookie(){return 17;}
    void slotFence(){
        if(++fences==2){
            put32(request->pool[Transfer].cpu+8,scenario==4?1:0);
            request->pool[Management].cpu[512]=scenario==5?0x36:0x20;
        }
    }
    void write(unsigned off,unsigned value){
        if(off!=0x58){Bus::write(off,value);return;}
        assert(value==1 && fences==1 && !submits);
        auto *d=request->pool[Transfer].cpu;
        assert(get32(d)==0x11000000 && get32(d+8)==15);
        assert(get32(d+16)==0x18000 && get32(d+20)==1);
        ++submits;
        regs[22]=1;
    }
    bool waitAndDrainSlot(uint64_t id,unsigned ms){
        assert(id==17 && ms==5000 && submits==1);
        if(scenario==2)slot.expire();
        regs[22]=0;
        regs[8]=1;
        slot.interrupt(id,regs[8],regs[22]);
        regs[8]=0;
        slot.callback(id);
        slot.returned(id);
        return scenario!=3;
    }
};
int main() {
    for(unsigned scenario=0;scenario<=5;++scenario){
        Integrated ops;
        ops.scenario=scenario;
        Backend<Integrated> backend(ops);
        Host host;
        assert(host.verifyNop(backend)==(scenario==0));
        assert(host.stage==(scenario?Stage::Nop:Stage::NopVerified));
        assert(!host.verifyNop(backend) && !host.start(backend));
        assert(!ops.postNop && ops.live==28 && ops.submits==unsigned(scenario!=1));
    }
    for(unsigned scenario=0;scenario<=5;scenario++){
        Integrated ops;
        ops.scenario=scenario;
        Backend<Integrated> backend(ops);
        Host host;
        assert(host.start(backend)==(scenario==0));
        assert(host.stage==(scenario?Stage::Nop:Stage::Ready));
        assert(!host.start(backend) && ops.live==28);
        assert(ops.submits==unsigned(scenario!=1));
        assert(ops.fences==(scenario==1?0u:scenario==2 || scenario==3?1u:2u));
    }
    for(unsigned when=0;when<2;++when) {
        for(unsigned kind=0;kind<=(when?14u:29u);++kind) {
            Platform ops;
            Backend<Platform> b(ops);
            Memory m{};
            auto domain=b.acquire();
            assert(b.checked(Stage::StopTransfer) && b.checked(Stage::StopHce));
            assert(prepare(b,m,domain));
            ops.regs[13]=1;
            assert(b.publishStopped(m) && b.startAndVerifyBoth(m));
            if(when)ops.injected=kind;
            else if(kind<=13)ops.inject(kind);
            else {
                unsigned n=kind-14;
                auto slot=m.pool[Transfer].cpu+(n<8?0:31*32);
                slot[(n%8)*4]^=1;
            }
            assert(b.nop(m).valid()==(kind==0));
            assert(!b.nop(m).valid());
            assert(ops.submits==(when || !kind ? 1u : 0u));
            assert(ops.live==28 && ops.writes==8);
        }
    }
    Platform p;
    Aperture a;
    auto d = p.acquireDomain();
    auto len = Aperture::length();
    assert(!a.attach(0, len, d) && !a.attach(1, len, d) && !a.attach(d.mask - 4095, len, d));
    assert(a.attach(4096, len, d) && !a.attach(4096, len, d));
    auto addr = a.reserveIova(rounded(Data));
    assert(addr == 4096 && !a.reserveIova(rounded(Data)));
    assert(!a.freeIova(addr, 4096) && a.freeIova(addr, rounded(Data)));
    assert(!a.freeIova(addr, rounded(Data)));
    for (unsigned i = 0; i <= 8; i++) {
        Platform ops;
        ops.breakAt = i;
        Backend<Platform> b(ops);
        Host h;
        assert(h.start(b) == (i == 0));
        assert(ops.writes == (i ? 2 : 8));
    }
}
