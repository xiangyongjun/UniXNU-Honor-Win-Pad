// GOP transfer only. The runtime must confirm BGRX from the firmware mode.
#include <IOKit/IOService.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOLib.h>
#include <pexpert/pexpert.h>
#include "HesBoard.h"
extern "C" IOService *native_gop_presenter_create();
extern "C" void native_legacy_gpu_complete(void *,int status) {
    IOLog("HES unexpected GPU completion %d\n",status);
}
static IOService *presenter;
extern "C" bool hes_start_gop(bool bgrxConfirmed) {
    // Called serially after IOKit and C++ metaclass initialization.
    if(presenter) return true;
    PE_Video v={};
    unsigned gpu=0;
    PE_parse_boot_argn("fb-gpu",&gpu,sizeof(gpu));
    if(!bgrxConfirmed || gpu || PE_current_console(&v) || v.v_offset ||
       !hes::framebuffer(v.v_baseAddr,v.v_width,v.v_height,v.v_rowBytes,v.v_length,
                         v.v_depth,v.v_rotate)) return false;
    auto parent=IOService::getResourceService();
    auto nub=new IOService;
    auto mem=IODeviceMemory::withRange(v.v_baseAddr,v.v_rowBytes*v.v_height);
    auto ranges=OSArray::withCapacity(1);
    auto service=native_gop_presenter_create();
    bool attached=false,started=false,linked=false,ok=false;
    if(parent && nub && mem && ranges && service && nub->init() && ranges->setObject(mem)) {
        nub->setDeviceMemory(ranges);
        nub->setName("HES-GOP");
        ok=(attached=nub->attach(parent)) && (started=nub->start(parent)) &&
           service->init() && (linked=service->attach(nub)) && service->start(nub);
    }
    if(ok) presenter=service;
    else {
        if(linked) service->detach(nub);
        OSSafeReleaseNULL(service);
        if(started) nub->stop(parent);
        if(attached) nub->detach(parent);
    }
    OSSafeReleaseNULL(nub);
    OSSafeReleaseNULL(mem);
    OSSafeReleaseNULL(ranges);
    return ok;
}
