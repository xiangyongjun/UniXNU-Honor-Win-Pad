extern OSObject *native_legacy_default_surface_create(OSObject *,uint32_t,uint32_t);
extern IOMemoryDescriptor *native_legacy_surface_descriptor(OSObject *);
extern IOReturn hes_present(IOService *,const NGPPresent &,NGPTransfer *);
volatile uint32_t hes_frame_count, hes_frame_state;
static void hes_strip_worker(void *arg,wait_result_t) {
    IOService *root=static_cast<IOService *>(arg);
    OSObject *buffers[2]={};
    IOMemoryMap *maps[2]={};
    IOService *home=IOService::getResourceService();
    IOService *presenter=nullptr;
    bool attached=false,started=false,valid=false;
#ifdef HES_SYSTEM_ROOT
    IOSleep(100);
#else
    IOSleep(3000);
#endif
#ifdef HES_QUIET_BOOT
    hes_first_mark(0);
#endif
    hes_frame_state=2;
    if(native_legacy_gop_physical!=0xfc800000ULL || !native_legacy_gop_virtual ||
       native_legacy_gop_width!=panelW || native_legacy_gop_height!=panelH ||
       native_legacy_gop_bytes!=panelBytes)goto done;
    valid=true;
    presenter=native_gop_presenter_create();
    if(!presenter || !home || !activeGOPNub || !presenter->init())goto done;
    native_gop_presenter_set_source(presenter,activeGOPNub);
    attached=presenter->attach(home);
    if(!attached)goto done;
    started=presenter->start(home);
    if(!started)goto done;
    for(unsigned i=0;i<2;i++){
        hes_frame_state=3+2*i;
        buffers[i]=native_legacy_default_surface_create(root,panelW,panelH);
        if(!buffers[i])goto done;
        hes_frame_state=4+2*i;
        IOMemoryDescriptor *mem=native_legacy_surface_descriptor(buffers[i]);
        if(mem)maps[i]=mem->map(kIOMapAnywhere);
        if(!maps[i] || !maps[i]->getVirtualAddress() || maps[i]->getLength()<panelBytes)goto done;
    }
    hes_frame_state=7;
    for(unsigned n=1;n<=frames;n++){
        IOMemoryMap *src=maps[(n-1)%2];
#ifdef HES_QUIET_BOOT
        // Preserve the existing boot image through the presenter handshake.
        if(n<=2)memcpy(reinterpret_cast<void *>(src->getVirtualAddress()),
                      reinterpret_cast<const void *>(native_legacy_gop_virtual),panelBytes);
#else
        paintPanel(reinterpret_cast<uint32_t *>(src->getVirtualAddress()),n);
#endif
        __asm__ volatile("dsb sy" ::: "memory");
        NGPPresent q={src->getVirtualAddress(),panelBytes,panelW,panelH,panelW*4,NGP_BGRX8888};
        NGPTransfer result={};
        if(hes_present(presenter,q,&result)!=kIOReturnSuccess || result.sequence!=n ||
           result.bytes!=panelBytes)goto done;
        hes_frame_count=n;
#if defined(HES_SYSTEM_ROOT) || defined(HES_USB_FAST_PRESENT)
        IOSleep(1);
#else
        IOSleep(350);
#endif
    }
#if defined(HES_DESKTOP) && defined(HES_SYSTEM_ROOT) && !defined(HES_QUIET_BOOT)
    // Calibrate against the existing colored test card, before desktop handoff.
    hes_scanout_sample(reinterpret_cast<const volatile unsigned *>(native_legacy_gop_virtual),
                       native_legacy_gop_bytes,panelW,panelH,panelW*4,0);
#endif
    hes_frame_state=8;
done:
#ifndef HES_QUIET_BOOT
    if(valid){
        statusCard(reinterpret_cast<volatile uint32_t *>(native_legacy_gop_virtual)+panelW*100,
                   hes_frame_state,hes_frame_count);
        __asm__ volatile("dsb sy" ::: "memory");
    }
#endif
    if(started)activeGOPPresenter=presenter;
    else if(presenter){
        if(attached)presenter->detach(home);
        presenter->release();
    }
    for(unsigned i=0;i<2;i++){
        if(maps[i])maps[i]->release();
        if(buffers[i])buffers[i]->release();
    }
    root->release();
    thread_terminate(current_thread());
}
