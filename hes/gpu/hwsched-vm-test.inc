// Host fault injection for the exact pre-publication check.
#include <cstring>
namespace VmTest {
using IOReturn=int;
enum {kIOReturnSuccess,kIOReturnNotReady,kIOReturnUnsupported,kIOReturnIOError};
enum {NativeAdrenoPhaseWrite,NativeAdrenoPhaseComplete};
uint32_t native_adreno_cp_image[22],native_adreno_cp_check[6],native_adreno_table_switches[8];
const char *first;
extern "C" void hesGmuVmStop(const char *s,unsigned rc,unsigned) { assert(rc); if(!first)first=s; }
bool success,restored,released,unmapped,destroyed;
void hes_record(const char *) {success=true;}
enum Case {Normal,Before,Create,Alloc,Clean,Map,Submit,Wait,Process,Acquire,Missing,Restore,
           Kernel,After,Unmap,Destroy,Release,Count};
Case fault;
struct NativeAdrenoSubmitBuffer {uint64_t handle,iova,bytes;};
struct NativeAdrenoMemory {
    uint32_t words[1024]{};
    int allocate(unsigned n,unsigned bits,bool contiguous,unsigned budget) {
        assert(n==4096 && bits==40 && contiguous && budget==4096);
        return fault==Alloc;
    }
    void *mapping(){return words;}
    int publishForDevice(unsigned,unsigned n,bool writes,bool wc,int) {
        assert(n==4096 && writes && wc && !words[64]); return fault==Clean;
    }
    int acquireDeviceWrites(unsigned,unsigned,int){return fault==Acquire;}
    int release(){assert(destroyed); released=true;return fault==Release;}
};
struct Vm {
    uint64_t table;
    NativeAdrenoMemory *page=nullptr;
    uint64_t ttbr0(){return table;}
    int map(NativeAdrenoMemory *p,unsigned,uint64_t addr,unsigned prot,unsigned,unsigned,uint64_t *h){
        assert(addr==0x50000000 && prot==3 && table==16);
        *h=4;page=p;return fault==Map;
    }
    int unmap(uint64_t h){assert(restored && h==4);unmapped=true;return fault==Unmap;}
} kernel{2},process{16};
struct NativeAdrenoProcessVm { Vm *vm(){return &process;} } space;
struct Driver {
    int observeContext(uint32_t *,uint32_t *){return fault==(restored?After:Before);}
    int createVm(NativeAdrenoProcessVm **p){*p=&space;return fault==Create;}
    void nextPriority(int){}
    int submit(Vm *v,NativeAdrenoSubmitBuffer *ib,int count,int,uint32_t *fence,int *){
        assert(v==&process && !kernel.page && count==1 && ib->handle==4 && ib->bytes==16);
        auto *w=v->page->words;
        assert(w[0]==0x703d8003 && w[1]==ib->iova+256 && !w[2] && !w[64]);
        if(fault==Submit)return 1;
        if(fault!=Missing)w[64]=w[3];
        *fence=1;return 0;
    }
    int waitAll(int *,unsigned){return fault==Wait;}
    int readTtbr0(uint64_t *seen){
        *seen=restored?kernel.table:process.table;
        if(fault==(restored?Kernel:Process))*seen=0;
        return 0;
    }
    int forgetVm(Vm *v,int *,unsigned){assert(v==&process);restored=true;return fault==Restore;}
    int destroyVm(NativeAdrenoProcessVm *){assert(unmapped);destroyed=true;return fault==Destroy;}
} driver;
struct {Driver *context=&driver,*submit=&driver; Vm *vm=&kernel;int clock=0;unsigned output_bits=40;} g;
#include "hwsched_vm.inc"
void test(){
    const char *names[Count]={"","BANK","CREATE","ALLOC","CLEAN","MAP","SUBMIT","WAIT","PROCESS",
        "ACQUIRE","WRITE","RESTORE","KERNEL","VERIFY","UNMAP","DESTROY","RELEASE"};
    for(int i=0;i<Count;i++){
        fault=Case(i);first=nullptr;success=restored=released=unmapped=destroyed=false;
        assert((checkCpSwitch()==0)==(i==Normal));
        assert(success==(i==Normal));
        if(i)assert(first && !std::strcmp(first,names[i]));
        assert(unmapped==(!i || i>=Unmap));
        assert(destroyed==(!i || i>=Destroy));
        assert(released==(!i || i==Release));
    }
    std::puts("GMU private VM proof: success and 16 failure paths passed");
}
}
