// Read-only macOS control pipe client. No device capture or reconfiguration.
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/usb/IOUSBLib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#ifdef HES_BOOT_LOG
enum { count=32, delay_us=8000 };
#else
enum { count=5, delay_us=100000 };
#endif
static int sample(IOUSBDeviceInterface500 **dev, UInt32 location, int limit) {
    UInt16 vid=0,pid=0;
    UInt32 port=0;
    if ((*dev)->GetLocationID(dev,&port) || port!=location ||
        (*dev)->GetDeviceVendor(dev,&vid) || vid!=0x1209 ||
        (*dev)->GetDeviceProduct(dev,&pid) || pid!=1) return 3;
    for (int i=0;i<limit;i++) {
        unsigned char bytes[96]={0};
        IOUSBDevRequestTO req={0};
        req.bmRequestType=0xc0;
        req.bRequest=0x5a;
        req.wValue=0x4845;
        req.wLength=sizeof bytes;
        req.pData=bytes;
#ifdef HES_BOOT_LOG
        // Single-core APFS startup can delay the device's polled EP0 worker.
        req.noDataTimeout=2500;
        req.completionTimeout=3000;
#else
        req.noDataTimeout=500;
        req.completionTimeout=700;
#endif
        IOReturn rc=(*dev)->DeviceRequestTO(dev,&req);
        if (rc || req.wLenDone!=sizeof bytes) {
            fprintf(stderr,"EP0 %08x (%u bytes)\n",rc,(unsigned)req.wLenDone);
            return 4;
        }
        if (fwrite(bytes,1,sizeof bytes,stdout)!=sizeof bytes || fflush(stdout))return 5;
#ifdef HES_BOOT_LOG
        // Drain queued messages immediately, including a panic during a quiet sample.
        if (!memcmp(bytes,"HES243-DD000243",15) || !memcmp(bytes,"HES243-DB000243",15)) limit=count;
#endif
        if(i+1<limit)usleep(delay_us);
    }
    return 0;
}

int main(int argc,char **argv) {
    int limit=count;
#ifdef HES_BOOT_LOG
    if(argc==4 && !strcmp(argv[3],"quiet"))limit=4;
    else
#endif
    if(argc!=3)return 1;
    uint64_t entry=strtoull(argv[1],NULL,0);
    UInt32 location=(UInt32)strtoul(argv[2],NULL,0);
    if(!entry || !location)return 1;
    io_service_t svc=IOServiceGetMatchingService(kIOMainPortDefault,IORegistryEntryIDMatching(entry));
    if(!svc)return 2;
    IOCFPlugInInterface **plugin=NULL;
    SInt32 score=0;
    IOReturn rc=IOCreatePlugInInterfaceForService(svc,kIOUSBDeviceUserClientTypeID,
        kIOCFPlugInInterfaceID,&plugin,&score);
    IOObjectRelease(svc);
    if(rc || !plugin)return 2;
    IOUSBDeviceInterface500 **dev=NULL;
    HRESULT hr=(*plugin)->QueryInterface(plugin,CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID500),(LPVOID*)&dev);
    IODestroyPlugInInterface(plugin);
    if(hr || !dev)return 2;
    int result=sample(dev,location,limit);
    (*dev)->Release(dev);
    return result;
}
