#include <cassert>
#include <cstdint>
#include <cstring>
using UINT8=uint8_t;
using UINTN=size_t;
using EFI_STATUS=int;
struct EFI_GUID {uint8_t bytes[16];};
struct EFI_DEVICE_PATH_PROTOCOL {uint8_t type,sub; uint16_t len;};
struct VENDOR_DEVICE_PATH {EFI_DEVICE_PATH_PROTOCOL node; EFI_GUID guid;};
struct UFS_DEVICE_PATH {EFI_DEVICE_PATH_PROTOCOL node; uint8_t a,b;};
using EFI_HANDLE=EFI_DEVICE_PATH_PROTOCOL*;
static EFI_GUID gEfiUfsLU0Guid{},gEfiUfsLU1Guid{{1}},gEfiUfsLU2Guid{{2}},gEfiUfsLU3Guid{{3}},
 gEfiUfsLU4Guid{{4}},gEfiUfsLU5Guid{{5}},gEfiUfsLU6Guid{{6}},gEfiUfsLU7Guid{{7}},
 gEfiUfsRPMBGuid{{8}},gEfiDevicePathProtocolGuid{};
enum {ByProtocol=2,HARDWARE_DEVICE_PATH=1,HW_VENDOR_DP=4,MESSAGING_DEVICE_PATH=3,MSG_UFS_DP=25};
#define EFI_ERROR(x) ((x)!=0)
#define DevicePathFromHandle(x) (x)
#define IsDevicePathValid(x,n) ((x)->len>=4)
#define IsDevicePathEnd(x) ((x)->type==127)
#define NextDevicePathNode(x) reinterpret_cast<EFI_DEVICE_PATH_PROTOCOL*>(reinterpret_cast<UINT8*>(x)+(x)->len)
#define DevicePathType(x) ((x)->type)
#define DevicePathSubType(x) ((x)->sub)
#define DevicePathNodeLength(x) ((x)->len)
#define CompareMem std::memcmp
static EFI_HANDLE paths[2];
static bool fail,freed;
static void FreePool(void *p){assert(p==paths && !freed);freed=true;}
struct Services {
    int LocateHandleBuffer(int,EFI_GUID*,void*,UINTN *n,EFI_HANDLE **out){
        if(fail)return 1;
        *n=2;*out=paths;return 0;
    }
};
int main(){
    Services bs,*gBS=&bs;
    struct {VENDOR_DEVICE_PATH v; EFI_DEVICE_PATH_PROTOCOL end;} a={{{1,4,20},{}},{127,255,4}};
    struct {UFS_DEVICE_PATH u; EFI_DEVICE_PATH_PROTOCOL end;} b={{{3,25,6},0,0},{127,255,4}};
    paths[0]=&a.v.node;paths[1]=&b.u.node;
    auto check=[&](unsigned want){
        freed=false;
        unsigned PathProbe=8;
#include "../scripts/ufs_paths.inc"
        assert(PathProbe==want && freed==!fail);
    };
    for(unsigned i=0;i<10;i++){
        a.v.guid.bytes[0]=i;
        check(i<8?5:i==8?6:4);
    }
    b.u.node.len=4;b.u.a=127;check(8);
    b.u.node.type=1;b.u.node.len=6;check(0);
    a.v.node.len=4;a.v.guid.bytes[0]=127;check(8);
    paths[0]=nullptr;check(8);
    fail=true;check(8);
}
