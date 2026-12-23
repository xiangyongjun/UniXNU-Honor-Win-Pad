#include <cassert>
#include <cstdint>
#include <cstring>
using UINT8=uint8_t;
using UINTN=size_t;
using EFI_STATUS=int;
using VOID=void;
struct EFI_DEVICE_PATH_PROTOCOL {uint8_t type,sub;uint16_t len;};
struct EFI_LOADED_IMAGE_PROTOCOL {EFI_DEVICE_PATH_PROTOCOL *FilePath;};
using EFI_HANDLE=EFI_LOADED_IMAGE_PROTOCOL*;
static int gEfiLoadedImageProtocolGuid;
enum {ByProtocol=2,MEDIA_DEVICE_PATH=4,MEDIA_PIWG_FW_FILE_DP=6};
#define CONST const
#define EFI_ERROR(x) ((x)!=0)
#define IsDevicePathValid(x,n) ((x)->len>=4)
#define IsDevicePathEnd(x) ((x)->type==127)
#define NextDevicePathNode(x) reinterpret_cast<EFI_DEVICE_PATH_PROTOCOL*>(reinterpret_cast<UINT8*>(x)+(x)->len)
#define DevicePathType(x) ((x)->type)
#define DevicePathSubType(x) ((x)->sub)
#define DevicePathNodeLength(x) ((x)->len)
#define CompareMem std::memcmp
static EFI_HANDLE handles[2];
static bool fail,freed;
static void FreePool(void *p){assert(p==handles && !freed);freed=true;}
struct Services {
    int LocateHandleBuffer(int,int*,void*,UINTN *n,EFI_HANDLE **out){
        if(fail)return 1;
        *n=2;*out=handles;return 0;
    }
    int HandleProtocol(EFI_HANDLE h,int*,void **out){*out=h;return !h;}
};
int main(){
    Services bs,*gBS=&bs;
    struct File {EFI_DEVICE_PATH_PROTOCOL node; UINT8 id[16]; EFI_DEVICE_PATH_PROTOCOL end;};
    File a={{4,6,20},{0x87,0xaf,0x64,0x1b,0x15,0x84,0x57,0x4b,0x9b,0x16,0x68,0x0d,0x70,0x91,0x3b,0x9f},{127,255,4}};
    File b=a;
    EFI_LOADED_IMAGE_PROTOCOL first{&a.node},second{&b.node};
    handles[0]=&first;handles[1]=&second;
    auto check=[&](unsigned want){
        freed=false;
        unsigned ImageProbe=8;
#include "../scripts/loaded_images.inc"
        assert(ImageProbe==want && freed==!fail);
    };
    check(1);
    b.id[0]^=1;check(5);
    b.node.type=1;check(3);
    b.node.len=0;check(9);
    second.FilePath=nullptr;check(3);
    handles[1]=nullptr;check(9);
    fail=true;check(8);
}
