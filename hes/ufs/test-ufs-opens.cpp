#include <cassert>
#include <cstdint>
#include <cstddef>
using UINT32=uint32_t;
using UINTN=size_t;
using EFI_STATUS=int;
using EFI_HANDLE=void*;
struct EFI_OPEN_PROTOCOL_INFORMATION_ENTRY {unsigned Attributes,OpenCount;};
constexpr int ByProtocol=2,EFI_NOT_FOUND=14;
constexpr unsigned EFI_OPEN_PROTOCOL_BY_DRIVER=16,EFI_OPEN_PROTOCOL_BY_CHILD_CONTROLLER=8,
                   EFI_OPEN_PROTOCOL_EXCLUSIVE=32;
#define EFI_ERROR(x) ((x)!=0)
static int gEdkiiUfsHostControllerProtocolGuid;
static EFI_HANDLE handles[2]={&handles[0],&handles[1]};
static EFI_OPEN_PROTOCOL_INFORMATION_ENTRY entry;
static unsigned mode,freed;
static void FreePool(void *p){
    assert(p==handles || p==&entry);
    ++freed;
}
struct Services {
    int LocateHandleBuffer(int,int*,void*,UINTN *n,EFI_HANDLE **out){
        if(!mode)return EFI_NOT_FOUND;
        if(mode==1)return 1;
        *n=mode==9?2:1;*out=handles;return 0;
    }
    int OpenProtocolInformation(EFI_HANDLE h,int*,EFI_OPEN_PROTOCOL_INFORMATION_ENTRY **out,UINTN *n){
        if(mode==2 || (mode==9 && h==handles[1]))return 1;
        if(mode==3)return 0;
        *n=1;
        if(mode==10)return 0;
        *out=&entry;
        entry={mode==4?2u:mode==5?8u:mode==6?16u:32u,mode==8?0u:1u};
        return 0;
    }
};
int main(){
    Services bs,*gBS=&bs;
    unsigned expected[]={0,8,9,1,3,7,7,7,9,15,9};
    for(mode=0;mode<11;++mode){
        UINT32 HostProbe=8;
        freed=0;
#include "../scripts/ufs_opens.inc"
        assert(HostProbe==expected[mode]);
        assert(freed==(mode<2?0u:mode<4 || mode==10?1u:2u));
    }
}
