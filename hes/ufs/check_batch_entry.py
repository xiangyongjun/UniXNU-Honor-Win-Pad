"""Run the active XNU entry against synthetic IOService, mapped pages and HCI."""
from pathlib import Path
import subprocess,tempfile
here=Path(__file__).resolve().parent
entry=(here.parent/'display/batch.inc').read_text()
mock=(here/'test-batch.cpp').read_text().split('struct RestoreMock')[0]
mock=mock.replace('w[1024]','w[16384]')
prefix=r'''
#include <cstdlib>
#include <cstring>
#include "occupancy179.h"
#include "exit_record.h"
#define HES_EXIT_RECORD 1
#include "../display/check118.h"
using vm_offset_t=uintptr_t;
unsigned scenario;
struct EntryMock:Mock{
    using Mock::Mock;
    void write(unsigned o,unsigned v){
        if(o==0x58 && w[0]==0x05000000){
            assert(commands==4 && w[283]==7 && w[280]==base+4096);
            ++commands;w[2]=0;regs[8]=0x401;regs[25]=1;w[264]=0x21;
            w[1024]=0;w[1025]=0;
            return;
        }
        Mock::write(o,v);
    }
};
EntryMock hci(0);
unsigned attr=0x10000,g[1024],cb[1024];
uintptr_t hesGrPage=uintptr_t(g),hesGrAttr=uintptr_t(&attr),hesBatchMode=uintptr_t(cb);
unsigned hesExitDelta=0x01100000;
hesufs::Occupancy179 hesOccupancy;
hesufs::LateHci hesLateHci{tr,tm};
struct IOService{
    IOService *held=nullptr;
    bool init(){return true;}
    bool open(IOService *c){if(held || scenario==5)return false;held=c;return true;}
    bool isOpen(IOService *c){return c==held;}
} observer, *hesObserver=&observer;
unsigned hesCheckRange(IOService *,unsigned){return 1;}
unsigned armcpu_spi_observe(unsigned n){assert(n==297);return scenario==6?0x85:0x81;}
constexpr unsigned tag=77,kIOMapAnywhere=1,kIOMapCopybackCache=2;
bool PE_parse_boot_argn(const char *k,unsigned *p,unsigned n){
    assert(n==4);
    *p=strcmp(k,"heshold117")==0?1+(base-0xb8000000)/65536:tag;
    return scenario!=2;
}
struct IOMemoryMap {
    unsigned getPhysicalAddress(){return base;}
    unsigned getLength(){return scenario==3?4096:65536;}
    uintptr_t getVirtualAddress(){return uintptr_t(hci.w);}
} mapping;
struct IODeviceMemory {
    static IODeviceMemory *withRange(unsigned b,unsigned n){
        assert(b==base && n==65536);static IODeviceMemory obj;return &obj;
    }
    IOMemoryMap *map(unsigned flags){assert(flags==3);return &mapping;}
};
void IODelay(unsigned us){assert(us==5);}
void IOSleep(unsigned){hci.wait();}
uint64_t hesDeviceClock(){static uint64_t tick=0;return ++tick;}
void batchPanel(volatile uint32_t *,const hesufs::BatchReport &){}
'''
# Replace only the physical accesses, barriers and display output.
prefix+='#define HES_JOINT_USB 1\n'+entry[entry.index('#ifdef HES_JOINT_USB'):entry.index('static void batchPanel')]
entry=entry[entry.index('struct BatchIO'):]
entry='#define HES_SYSTEM_ROOT 1\n'+entry.replace('#ifdef HES_ACTIVE_BATCH', '#undef HES_SYSTEM_ROOT\n#ifdef HES_ACTIVE_BATCH',1)
a=entry.index('    uint32_t read(')
b=entry.index('    unsigned shorts=',a)
entry=entry[:a]+'''    uint32_t read(unsigned off){return hci.read(off);}
    void write(unsigned off,uint32_t val){hci.write(off,val);}
    void sync(){hci.sync();}
'''+entry[b:]
entry=entry.replace('__asm__ volatile("dsb sy" ::: "memory");','').replace('__asm__ volatile("mrs %0, ctr_el0":"=r"(ctr));','ctr=4u<<16;')
suffix=r'''
int main(int argc,char **argv){
    assert(argc==2);scenario=unsigned(atoi(argv[1]));
    g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
    g[512]=0x80000060;g[514]=0x80020800;g[770]=2;g[515]=0x40;g[771]=0x20003;
    cb[0]=0x0a9f00e0;cb[22]=0x400;
    for(unsigned i=0;i<3;i++)assert(hesOccupancy.sample([](unsigned off){return g[off/4];}));
    for(unsigned i=0;i<16384-16;i++)hci.w[i]=((i&1)?tag:base)^(0x9e3779b9u*i);
    auto p=hci.w+16384-16;
    p[0]=0x61008585;p[1]=base|0x1000;p[2]=tag;
    unsigned offsets[]={0x50,0x54,0x70,0x74,0x58,0x78,0x60,0x80,0x30,0x20,0x24,0x34};
    for(unsigned i=0;i<12;i++)p[i+3]=hci.read(offsets[i]);
    p[4]|=((0x1400u<<14)|0x140u)<<4;p[6]|=0x10f000u<<4;
    if(scenario==8)p[6]|=0x100;
    p[15]=2166136261u;
    for(unsigned i=0;i<15;i++)p[15]=(p[15]^p[i])*16777619u;
    if(scenario==1)hesExitDelta|=1;
    if(scenario==4)p[15]^=1;
    if(scenario==7)g[770]=3;
    if(scenario==9)hci.regs[0x50/4]+=4096;
    if(scenario==10)hci.w[8192]^=1;
    if(scenario==11)cb[0]|=1;
    if(scenario==12)g[515]|=0x80000000;
    if(scenario==13)hci.fault=10;
    hesufs::BatchReport r{};
    runBatch(nullptr,r);
    unsigned errors[]={0x48,0x20,0x21,0x22,0x23,0x24,0x25,0x25,0x23,1,0x23,0x25,0x25,19};
    assert(r.error==errors[scenario]);
    if(!scenario)assert(r.stage==0x20 && !r.restored && hci.commands==5);
    else if(scenario==13)assert(hci.commands==1 && r.stage==4 && !r.restored);
    else assert(!hci.writes);
    unsigned writes=hci.writes;
    hesufs::BatchReport again{};
    runBatch(nullptr,again);
    assert(!again.stage && hci.writes==writes);
    if(!scenario){
        BatchIO io{};io.client=observer.held;
        assert(io.held());
        auto checkSnapshot=[&](){
            io.rootRead=true;
            auto ticks=io.routeTicks;
            assert(io.held() && io.routeTicks==ticks+1);
            for(unsigned i=0;i<116;i++){
                g[512+i]^=1;
                assert(!io.held());
                g[512+i]^=1;
                if(g[512+i]>>31){
                    g[768+i]^=1;
                    assert(!io.held());
                    g[768+i]^=1;
                }
            }
            assert(io.held());
            io.rootRead=false;
        };
        checkSnapshot();
        unsigned usb[23]={};
        jointInventory=hesOccupancy.inv;
        g[515]=jointInventory.match[3]=0x80000040;
        g[771]=jointInventory.route[3]=3;
        assert(!io.held());
        jointCb=usb;
        usb[0]=jointControl=0x1027;usb[8]=jointLo=0x1000;usb[9]=jointHi=0x30000;
        assert(io.held());
        checkSnapshot();
        usb[8]^=4096;assert(!io.held());usb[8]^=4096;
        usb[22]=1;assert(!io.held());usb[22]=0;
        g[770]=3;assert(!io.held());g[770]=2;
        g[771]=0;assert(!io.held());g[771]=3;
        jointCb=nullptr;g[515]=0x40;g[771]=0x20003;
        assert(io.held());
    }
    delete observer.held;
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'entry'
    subprocess.run(['xcrun','clang++','-std=c++17','-I',str(here),'-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-x','c++','-','-o',exe],input=mock+prefix+entry+suffix,text=True,check=True)
    for n in range(14):subprocess.run([exe,str(n)],check=True)
print('14 simulated XNU entry and single-shot cases OK')
