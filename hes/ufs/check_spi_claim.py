"""Exercise actual ArmCpu registration gates with a mock hardware backend."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[2]
src=(root/'upstream/drivers/ArmCpu/ArmCpu.cpp').read_text()
fn=src[src.index('static void *gSpiOwner['):src.index('// Usable from primary IRQ context;')]
code=r'''
#include <cassert>
#include <stdint.h>
#include <mutex>
#include <thread>
using IOLock=std::mutex;
using IOReturn=int;
constexpr int kIOReturnSuccess=0,kIOReturnBadArgument=1,kIOReturnNoResources=2,kIOReturnExclusiveAccess=3;
constexpr unsigned ARMCPU_SPI_SLOTS=24;
struct Spi {uint32_t id;void (*handler)(void*);void *context;uint64_t count;};
static Spi gSpi[24];
static unsigned gSpiUsed,gSpiRoutes[1024],gDist=1,armcpu_gic_ready=1,observed=129,calls;
static IOLock lock;
static IOLock *spiRegistrationLock(){return &lock;}
static void IOLockLock(IOLock *l){l->lock();}
static void IOLockUnlock(IOLock *l){l->unlock();}
static unsigned read32(unsigned,unsigned){return 0;}
static unsigned armcpu_spi_observe(unsigned id){return observed|(gSpiRoutes[id]?32:0);}
static int spiAttachUnlocked(unsigned id,bool,void (*f)(void*),void *p,uint32_t*,uint64_t*){
    ++calls;gSpi[gSpiUsed++]={id,f,p,0};gSpiRoutes[id]=1;return 0;
}
''' + fn + r'''
int main(){
    int a,b;
    auto f=[](void*){};
    auto take=[](void *p){return armcpu_spi_claim(297,p,true);};
    auto drop=[](void *p){return armcpu_spi_claim(297,p,false);};
    assert(!take(nullptr) && !armcpu_spi_claim(1020,&a,true));
    for(observed=0;observed<256;observed++)if(observed!=129)assert(!take(&a));
    observed=129;
    gSpiUsed=24;assert(!take(&a));gSpiUsed=0;
    for(unsigned i=0;i<64;i++){
        int x=0,y=0;
        std::thread t([&]{x=take(&a);});
        y=take(&b);t.join();
        assert(x+y==1 && !drop(x?&b:&a) && drop(x?&a:&b));
    }
    assert(take(&a) && !take(&a));
    assert(armcpu_spi_share(297,f,&b)==3);
    assert(armcpu_spi_attach(297,false,f,&b,nullptr,nullptr)==3);
    assert(armcpu_spi_attach(297,true,f,&a,nullptr,nullptr)==3);
    observed=133;
    assert(armcpu_spi_attach(297,false,f,&a,nullptr,nullptr)==3 && !calls);
    assert(drop(&a));observed=129;
    assert(take(&a) && !armcpu_spi_attach(297,false,f,&a,nullptr,nullptr));
    assert(calls==1 && !drop(&a) && !take(&b) && armcpu_spi_share(297,f,&b)==3);
    assert(!armcpu_spi_share(298,f,&b) && calls==2);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-x','c++','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print('SPI claim, competition, sharing, pending and lifetime OK')
