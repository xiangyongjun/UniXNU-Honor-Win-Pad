"""Exercise the mixed DMA/loan path with simulated wired kernel pages."""
from pathlib import Path
import subprocess,tempfile
here=Path(__file__).resolve().parent
src=(here.parent/'display/canoe_client.inc').read_text()
src=src[src.index('static unsigned hesClientStats'):src.index('static void hesClientSync')]+src[src.index('extern "C" int hesWideClient'):]
code=r'''
#include "canoe_pool.h"
#include <cassert>
using IOByteCount=uint64_t;
constexpr int kIOMemoryMapperNone=0,kIODirectionIn=1,kIOReturnSuccess=0;
constexpr uintptr_t kernel=0xfffffff000000000ull;
constexpr uint64_t bus=0x123450000ull;
unsigned fault,flushes,submitted,released,held,queries;
unsigned clientBytes(){return fault>=12 ? 56*4096 : 8192;}
uint64_t clientPage(uint64_t off){
    if(fault==15 && off==28*4096)return bus; // second slice aliases the first
    return bus+off*((fault==8 || fault==13)?2:1);
}
constexpr bool hesGenericDMA=true;
unsigned views=0,kernel_task=1,kIOMapAnywhere=2;
struct IOMemoryMap {
    uintptr_t getVirtualAddress(){return kernel;}
    unsigned getLength(){return fault==11?4096:clientBytes();}
    void release(){assert(views==1);--views;}
} testView;
struct IOMemoryDescriptor {
    IOMemoryMap *createMappingInTask(unsigned t,unsigned a,unsigned flags,uint64_t off,unsigned len){
        assert(held && t==1 && !a && flags==2 && !off && len==clientBytes());
        if(fault==10)return nullptr;
        ++views;return &testView;
    }
    unsigned getDirection(){return kIODirectionIn;}
    unsigned getLength(){return clientBytes();}
    int prepare(int){if(fault==1)return 1;++held;return 0;}
    int complete(int){--held;return 0;}
    void retain(){++held;}
    void *getBytesNoCopy(uint64_t,unsigned){return (void *)(kernel+(fault==2));}
    uint64_t getPhysicalSegment(uint64_t off,IOByteCount *n,int){
        assert(!(off&4095) && off<clientBytes());++queries;
        *n=fault==3?2048:fault==12?~0ull:fault==14?3*4096+123:
            (fault==8 || fault==13 || fault==15)?4096:clientBytes()-off;
        return clientPage(off);
    }
};
#define OSDynamicCast(t,b) (fault>=9?nullptr:(b))
struct {unsigned load(unsigned){return fault==4?1:0x0a9f00e0;}} diskIO;
unsigned diskBase=0xbf580000,hesBatchMode=1;
uint64_t hesClientPhys(uintptr_t v){return clientPage(v-kernel)+(fault==5 && v!=kernel);}
bool hesClientManaged(unsigned pn){
    assert(held && (uint64_t(pn)<<12)>=bus);
    return fault!=10 && !(fault==18 && (uint64_t(pn)<<12)==bus+4096);
}
unsigned hesClientCache(unsigned pn){
    assert(hesClientManaged(pn));
    return fault==11 || fault==19 ? 1 : 2;
}
uintptr_t hesClientAlias(uint64_t pa){
    assert(hesClientCache(pa>>12)==2);return kernel+0x1000000+(pa-bus);
}
uint64_t hesClientWritable(uintptr_t alias){
    if(fault==9 || (fault==20 && alias!=kernel+0x1000000))return 0;
    return bus+alias-(kernel+0x1000000);
}
void hesClientSync(unsigned char *const *v,unsigned n){
    assert(held && n==clientBytes()/4096);
    for(unsigned i=0;i<n;i++){
        uintptr_t expected=kernel+i*4096;
        if((fault>=12 && fault<18) || fault==21)expected=hesClientAlias(clientPage(i*4096));
        assert(uintptr_t(v[i])==expected);
    }
    ++flushes;
}
struct {struct Engine {bool scatterReady(const hesufs::CanoePool::Scatter &s,unsigned n,unsigned){
    return s.count==n && s.pa[1]==bus+8192;}} engine;} canoeIO;
unsigned hesQueueRead(unsigned,unsigned,bool,unsigned *peer,uint64_t a,const hesufs::CanoePool::Scatter *sg,uint64_t b){
    assert(!peer && !b);
    assert(bool(sg)==(fault==8));
    assert(a==bus && flushes==1);++submitted;return fault==6?hesufs::CanoePool::slots:0;
}
bool hesWaitSlot(unsigned,bool direct){assert(direct);return fault!=7;}
void hesWideRelease(unsigned){++released;}
''' + src + r'''
int main(){
    for(fault=0;fault<=8;fault++){
        held=flushes=submitted=released=queries=0;
        IOMemoryDescriptor d;unsigned char *ptrs[2]={};
        IOMemoryMap *m=nullptr;int rc=hesWideClient(&d,0,57510656,2,ptrs,&m);assert(!m);
        auto p=ptrs[0];
        if(!fault || fault==5 || fault==8)assert(queries==(fault==8?2u:1u));
        if(!fault || fault==8)assert(rc==1 && held==1 && flushes==2 && released==1 && uintptr_t(p)==kernel);
        else if(fault==7)assert(rc<0 && held==2 && !released && !p);
        else assert(!rc && !held && !released && !p && submitted==unsigned(fault==6));
    }
}
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-I',str(here),'-x','c++','-','-o',d+'/test'],input=code,text=True,check=True)
    subprocess.run([d+'/test'],check=True)
print('Client pin, cache synchronization, fragment/translation fallback, saturation and quarantine OK')
