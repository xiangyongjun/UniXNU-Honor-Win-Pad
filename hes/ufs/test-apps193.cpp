#include "apps193.h"
#include <cassert>
using namespace hesufs;
using Gate=Apps193;
static Registry owner{};
static Start152 start;
static Usb152::Handoff h{0x13908,0x80303,0x4ffff,0x80010,0x8ff10};
static uint64_t pages[]={0x80000000,0x80001000,0x80002000,0x80003000,0x80004000,0x80005000};
static unsigned calls,stop;
static bool held(uintptr_t id,uintptr_t domain,uint64_t epoch,unsigned slot,unsigned sid,unsigned cb,unsigned asid){
    assert(id==7 && domain==8 && slot==3 && sid==64 && cb==3 && asid==3);
    assert(Gate::ufs(owner).status==Gate::contention);
    assert(Gate::usb(start,owner,h,domain,epoch,held,pages)==Gate::contention);
    return epoch==11 && ++calls!=stop;
}
int main(){
    alignas(4096) uint32_t g[1024]{},a[1024]{},c[1024]{};
    g[0]=0x002d0406;g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;
    g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
    a[3]=0x100ff;c[0]=0xe0;c[22]=0x400;
    unsigned valid=0;
    assert(start.observe(g,a,c,h,[](){},[](){return true;},valid)==0x47);
    auto run=[](){return Gate::usb(start,owner,h,8,11,held,pages);};
    assert(run()==Gate::unavailable);
    owner.instance=7;owner.exclusive=owner.coherent=owner.quiescent=true;owner.mask=0xffffffff;
    owner.usb={7,0,0,64,1,1,1,true,false,false,false,false,false};
    owner.gr0=g;owner.gr1=a;owner.freePages[3]=c;
    owner.pageAvailable=[](uintptr_t d,uint64_t pa){return d==8 && pa<0x80006000;};
    assert(Gate::ufs(owner).status==Gate::unavailable);
    owner.ufs={7,9,9,96,1,1,1,true,true,true,true,false,false};
    assert(Gate::ufs(owner).status==Gate::checked && Gate::ufs(owner).client.active==9);
    assert(Gate::usb(start,owner,h,9,11,held,pages)==Gate::rejected);
    assert(Gate::usb(start,owner,h,8,10,held,pages)==Gate::rejected);
    assert(run()==Gate::checked && calls==15);
    calls=0;stop=8;
    assert(run()==Gate::isolatedDomain && owner.usbQuarantined);
    Registry other{};
    assert(Gate::ufs(other).status==Gate::isolatedDomain && !Gate::ufs(other).client.active);
    assert(Gate::usb(start,other,h,8,11,held,pages)==Gate::isolatedDomain);
}
