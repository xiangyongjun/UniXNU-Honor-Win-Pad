#include <cassert>
#include <cstdint>
using UINTN=uintptr_t;
using UINT64=uint64_t;
using UINT32=uint32_t;
#define CONST const
struct EFI_RUNTIME_SERVICES {
    struct {UINT32 HeaderSize=sizeof(EFI_RUNTIME_SERVICES);} Hdr;
    UINTN GetTime=1,SetTime=1,GetWakeupTime=1,SetWakeupTime=1,SetVirtualAddressMap=1,
          ConvertPointer=1,GetVariable=1,GetNextVariableName=1,SetVariable=1,
          GetNextHighMonotonicCount=1,ResetSystem=1,UpdateCapsule=1,
          QueryCapsuleCapabilities=1,QueryVariableInfo=1;
};
int main(){
    EFI_RUNTIME_SERVICES rt{};
    struct System { EFI_RUNTIME_SERVICES *RuntimeServices; } st{&rt};
    auto gST=&st;
    unsigned Check116=8,Held116=1,RawTypes=0x8585;
    UINT32 RawSpan[]={0x10001,0x10002},RawQueues[]={0x11000,1,0x12000,1};
    auto check=[&](unsigned expected){
#include "../scripts/runtime_overlap.inc"
        assert(RuntimeProbe==expected);
    };
    check(0);
    rt.GetTime=0x11000;check(0);
    rt.GetTime=0x100010000;check(1);
    rt.GetTime=0x100013fff;check(1);
    rt.GetTime=0x100014000;check(0);
    rt.GetVariable=0x100011ffc;check(3);
    rt.QueryVariableInfo=0x100012000;check(7);
    rt.ResetSystem=0;check(15);
    rt.ResetSystem=1;RawSpan[1]++;check(8);
    RawSpan[1]--;RawQueues[2]++;check(8);
    RawQueues[2]--;RawTypes=0x0505;check(8);
    RawTypes=0x8585;--rt.Hdr.HeaderSize;check(8);
    st.RuntimeServices=nullptr;check(8);
    gST=nullptr;check(8);
}
