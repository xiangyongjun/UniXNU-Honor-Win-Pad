#include "../usb/trial192.h"
#include <cassert>
#include "../usb/xdci_setup243.h"
using namespace hesufs;
struct Pages {
    alignas(4096) static inline uint8_t bytes[24576];
    static inline unsigned live;
    static inline uint64_t shift;
    static uint8_t *alloc(size_t n){
        unsigned bit=n==16384?1:2;
        assert((n==16384 || n==8192) && !(live&bit));
        live|=bit;
        return bytes+(bit==1?0:16384);
    }
    static uint64_t translate(uint8_t *p){
        return 0x80000000ULL+uint64_t(p-bytes)+shift;
    }
    static void release(uint8_t *p,size_t n){
        auto bit=n==16384?1u:2u;
        assert(live&bit);
        if(bit==2)for(unsigned i=0;i<n;i++)assert(!p[i]);
        live&=~bit;
    }
};
static void setupMapping(unsigned fault){
    using Setup=hesusb::XdciSetup243;
    Pages::shift=1ULL<<32;
    Wired<Pages> mem;
    Tables t;
    auto root=mem.buildRoot(t,Setup::io.events);
    auto events=mem.pin(8192);
    assert(root && events);
    auto &page=*reinterpret_cast<hesusb::Trb162::Page*>(events+4096);
    uint64_t a=0,b=0;
    assert(mem.physical(events,a) && mem.physical(events+4096,b));
    assert(t.mapCoherentRW(Setup::io.events,fault==1?b:a));
    assert(t.mapCoherentRW(Setup::io.trb,fault==1?a:b));
    Setup adapter;
    Setup::Descriptor native{0x100400000ULL,8,0xc23};
    if(fault==2)native.size=9;
    if(fault==3)native.ctrl=0x823;
    if(fault==4)native.payload=~0ULL;
    Setup::Addresses out{};
    bool ok=adapter.prepare(t,mem,fault==14?0:8,root,events,page,native,out);
    assert(ok==(fault==0 || (fault>=5 && fault!=14)));
    if(ok){
        assert(out.events==0xa0000000 && out.trb==0xa0001000 && out.setup==0xa0001040);
        assert(page.lo==out.setup && !page.hi && page.ctrl==0xc23 && page.size==8);
        uint8_t packet[8]={0x80,6,0,1,0,0,8,0},dest[8]={};
        for(unsigned i=0;i<8;i++)page.bytes[i]=packet[i];
        if(fault!=5)page.ctrl&=~1u;
        if(fault!=6)page.size=0;
        if(fault==7)page.lo+=16;
        if(fault==8)native.payload+=16;
        if(fault==15)Pages::shift+=4096;
        if(fault==16)Pages::bytes[3*4096+16]=1;
        if(fault==9)Pages::bytes[3*4096+8]^=1;
        unsigned event=fault==10?0x42:fault==11?0x1040:0x40;
        *reinterpret_cast<uint32_t*>(events)=event;
        unsigned acks=0;
        auto ack=[&](unsigned n){assert(n==4);++acks;return fault!=12;};
        assert(adapter.finish(fault==13?8:4,ack,native,dest)==!fault);
        assert(!adapter.finish(4,ack,native,dest));
        assert(acks==unsigned(!fault || fault==12));
        for(unsigned i=0;i<8;i++)assert(dest[i]==(fault?0:packet[i]));
        assert(native.size==(fault?8u:0u) && native.ctrl==(fault?0xc23u:0xc22u));
    }else assert(!out.events && !out.trb && !out.setup && !page.ctrl);
    __builtin_memset(events,0,8192);
    mem.unpin(events,8192);mem.unpin(root,16384);
    assert(mem.empty() && !Pages::live);
}
struct Lease243 {
    unsigned mode,checks=0,attempts=0,acks=0;
    uintptr_t owner(){return 7;}
    uint64_t epoch(){return 1;}
    bool held(uintptr_t id,uint64_t gen){return id==7 && gen==1 && mode!=1;}
    bool available(uintptr_t,uint64_t,uint64_t pa){
        assert(pa==Pages::translate(Pages::bytes+checks*4096));++checks;
        return mode!=2 || checks!=6;
    }
    bool attach(uintptr_t,uint64_t,uint64_t root){
        assert(checks==6 && root==Pages::translate(Pages::bytes));++attempts;
        if(mode==7)Pages::bytes[3*4096+16]=1;
        return mode!=3;
    }
    bool current(uintptr_t,uint64_t,uint64_t){return mode!=4;}
    bool ack(uintptr_t,uint64_t,unsigned n){assert(n==4);++acks;return true;}
    bool haltDetachInvalidate(uintptr_t,uint64_t,uint64_t){return mode!=5;}
};
static void lifecycle(unsigned mode){
    Pages::shift=1ULL<<32;
    Lease243 lease{mode};
    hesusb::SetupDomain243<Pages> dma;
    hesusb::XdciSetup243::Descriptor desc{0x100400000ULL,8,0xc23};
    hesusb::XdciSetup243::Addresses io{};
    bool ok=dma.start(lease,desc,io);
    assert(ok==(mode==0 || mode==5 || mode==6));
    assert(bool(io.events)==ok);
    if(!lease.attempts)return;
    if(ok){
        auto ring=reinterpret_cast<uint32_t*>(Pages::bytes+16384);
        auto &page=*reinterpret_cast<hesusb::Trb162::Page*>(Pages::bytes+20480);
        *ring=0x40;page.bytes[0]=0x80;page.bytes[1]=6;page.size=0;page.ctrl=0xc22;
        uint8_t packet[8]{};
        if(mode==6)lease.mode=4;
        assert(dma.finish(lease,4,desc,packet)==(mode!=6));
        assert(lease.acks==unsigned(mode!=6) && packet[0]==(mode==6?0:128));
        assert(!dma.finish(lease,4,desc,packet));
    }
    if(mode==5)assert(!dma.stop(lease) && Pages::live==3);
    lease.mode=0;
    assert(dma.stop(lease) && !Pages::live && !dma.stop(lease));
}
#include "../usb/cb3_243.h"
struct Platform243 : Lease243 {
    bool stopped=true;
    bool held(uintptr_t o,uint64_t e,unsigned slot,unsigned sid,unsigned bank,unsigned asid){
        return Lease243::held(o,e) && slot==3 && sid==64 && bank==3 && asid==3;
    }
    bool waitUs(unsigned){return false;}
    bool halted(){return stopped;}
    bool halt(){return stopped;}
};
int main(){
    Pages::shift=1ULL<<32;
    assert(hesusb::checkSetupPages243<Pages>()==9 && !Pages::live);
    Pages::shift=1ULL<<36;
    assert(hesusb::checkSetupPages243<Pages>()==1 && !Pages::live);
    for(unsigned mode=0;mode<8;mode++){lifecycle(mode);assert(!Pages::live);}
    for(unsigned i=0;i<17;i++)setupMapping(i);
    alignas(4096) uint32_t g[1024]{},a[1024]{},c[1024]{};
    g[0]=0x002d0406;g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;
    g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
    a[3]=0x100ff;c[0]=0xe0;c[22]=0x400;
    {
        Pages::shift=1ULL<<32;
        Platform243 platform{};
        hesusb::UsbBank243 bank(platform,g,a,c);
        hesusb::SetupDomain243<Pages> dma;
        hesusb::XdciSetup243::Descriptor d{0x100400000ULL,8,0xc23};
        hesusb::XdciSetup243::Addresses io{};
        assert(dma.start(bank,d,io));
        assert(g[515]==0x80000040 && g[771]==3 && g[512]==0x80000060 && !g[768]);
        auto current=[&](){return bank.current(7,1,Pages::translate(Pages::bytes));};
        assert(current());
        for(unsigned slot=0;slot<116;++slot){
            g[512+slot]^=1;
            assert(!current() && !current());
            g[512+slot]^=1;
            assert(current());
        }
        g[771]=4;
        assert(!current());
        g[771]=3;
        assert(current());
        assert(c[8]==0x80000000 && c[9]==0x30001 && c[0x610/4]==3);
        auto &page=*reinterpret_cast<hesusb::Trb162::Page*>(Pages::bytes+20480);
        *reinterpret_cast<uint32_t*>(Pages::bytes+16384)=0x40;
        page.bytes[0]=0x80;page.bytes[1]=6;page.size=0;page.ctrl=0xc22;
        uint8_t packet[8]{};
        assert(dma.finish(bank,4,d,packet) && packet[1]==6 && platform.acks==1);
        platform.stopped=false;
        assert(!dma.stop(bank) && Pages::live==3 && g[515]==0x80000040);
        platform.stopped=true;c[0x7f4/4]=1;
        assert(!dma.stop(bank) && Pages::live==3 && g[515]==0x40);
        c[0x7f4/4]=0;
        assert(dma.stop(bank) && !Pages::live && g[771]==0x20003 && !c[9] && c[0]==0xe0);
    }
    Usb152::Handoff h{0x13908,0x80303,0x4ffff,0x80010,0x8ff10};
    for(unsigned mode=0;mode<11;mode++){
        Pages::shift=0;
        {
            Start152 s;
            hesusb::Trial192<Pages> trial;
            hesusb::Audit157 audit{};
            unsigned valid=0;
            Plan153::Request request{0x340,0x4ffff,0x4ffff};
            request.localAsid=3;
            assert(s.observe(g,a,c,h,[](){},[&](){
                return trial.runPinned([&](){
                    assert(!trial.finish(audit,[](auto&){assert(false);return true;}));
                    assert(Pages::live==3);
                    return true;
                },audit,[](uint32_t,auto,auto&){});
            },valid,&request)==0x57);
            assert(request.progress==5 && Pages::live==3);
            Registry owner{};
            owner.instance=7;owner.exclusive=owner.coherent=owner.quiescent=true;
            owner.mask=0xffffffff;owner.gr0=g;owner.gr1=a;owner.freePages[3]=c;
            owner.usb={7,0,0,64,1,1,1,true,false,false,false,false,false};
            owner.pageAvailable=[](uintptr_t domain,uint64_t pa){
                return domain==8 && Pages::live==3 && pa>=0x80000000 && pa<0x80006000;
            };
            Platform192::Held held=[](uintptr_t,uintptr_t,uint64_t epoch,unsigned,unsigned,unsigned,unsigned){return epoch==1;};
            if(mode==10){
                assert(trial.finish(audit,[](auto&){return true;}));
                alignas(4096) uint32_t regs[1024]{};
                regs[72]=0x33313130;regs[451]=1u<<22;
                hesusb::SetupSession243<Pages> session(owner,8,1,held,h,regs,[](unsigned){return true;});
                hesusb::XdciSetup243::Descriptor desc{0x100400000ULL,8,0xc23};
                hesusb::XdciSetup243::Addresses io{};
                assert(session.open(desc,io) && session.needsClose());
                assert(regs[256]==io.events && regs[258]==0x80001000 && !owner.freePages[3]);
                assert(session.close() && !session.needsClose() && !regs[256] && !regs[258]);
                assert(owner.freePages[3]==c && !Pages::live);
                continue;
            }
            if(mode>=6 && mode<=8){
                assert(trial.finishOwned(audit,s,owner,h,8,mode==7?2:1,mode==8?nullptr:held)==(mode==6));
                assert(!Pages::live && owner.freePages[3]==c && owner.usbBank==~0u);
            }else if(mode!=5){
                bool ok=trial.finish(audit,[&](const uint64_t (&pages)[6]){
                    assert(Pages::live==3);
                    assert(!trial.finish(audit,[](auto&){assert(false);return true;}));
                    assert(Pages::live==3);
                    auto result=Platform192::inspect(s,owner,h,8,mode==1?2:1,held,pages);
                    assert(result==(mode==1?Usb152::denied:Usb152::complete));
                    if(mode==9){
                        // A substituted audit must not change the callback's pages.
                        auto first=pages[0];
                        audit.saved[0]+=4096;
                        assert(pages[0]==first);
                    }
                    if(mode==2)Pages::shift=4096;
                    if(mode==3)Pages::bytes[8]=1;
                    return result==Usb152::complete && mode!=4;
                });
                assert(ok==(mode==0) && !Pages::live);
                assert(!trial.finish(audit,[](auto&){assert(false);return true;}));
            }
        }
        assert(!Pages::live);
    }

    // D243 pre-publication boot with only the retained UFS and CB2 streams.
    // Complete the endpoint commands, then time out without a host.
    g[513]=0x80000061;g[769]=2;
    static uint32_t *regs=nullptr;
    alignas(4096) uint32_t device[1024]{};
    regs=device;device[72]=0x33313130;device[451]=1u<<22;
    auto wait=[](unsigned n){
        if(n==1){regs[515]&=~0x400u;regs[519]&=~0x400u;}
        return true;
    };
    Pages::shift=1ULL<<32;
    unsigned result=hesusb::EarlyUsb243<Pages>::run(g,a,c,device,h,
        [](){return true;},[](){return 0u;},[](){},wait);
    using Bank=hesusb::UsbBank243<Platform243>;
    for(unsigned word=0;word<8192;++word)
        assert(Bank::validControl(word)==(word==33 || word==39 || word==4129 || word==4135));
    assert(hesusb::EarlyUsb243<Pages>::firstRead==Bank::request);
    assert(result==0xe6060a10 && !Pages::live);
    assert(!device[256] && !device[258] && !device[450] && !device[456]);
    assert(g[515]==64 && g[771]==0x20003 && !c[9] && c[0]==0xe0);
}
