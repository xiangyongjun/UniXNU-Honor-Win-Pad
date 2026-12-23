#include <Uefi.h>
#define CopyMem(dst,src,len) __builtin_memcpy(dst,src,len)
#include "../scripts/free127.inc"
static UINT64 storage[16384];
EFI_STATUS EFIAPI Probe(EFI_HANDLE image,EFI_SYSTEM_TABLE *st){
    (void)image;
    UINTN bytes=sizeof(storage),key,step;
    UINT32 version;
    EFI_STATUS rc=st->BootServices->GetMemoryMap(&bytes,(EFI_MEMORY_DESCRIPTOR *)storage,&key,&step,&version);
    if(rc!=EFI_SUCCESS)return rc;
    UINT32 count=0,first=0,open=0,range=0;
    for(UINT32 i=0;i<=2048;i++){
        if(Free127(storage,bytes,step,i)){
            if(!open)first=i;
            open=1;
        }else if(open){
            if(count==INDEX127)range=(first<<12)|i;
            count++;open=0;
        }
    }
    return 0x4127000000000000ULL|((UINT64)count<<24)|range;
}
