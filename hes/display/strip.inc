extern OSObject *native_legacy_default_surface_create(OSObject *,uint32_t,uint32_t);
extern IOMemoryDescriptor *native_legacy_surface_descriptor(OSObject *);
volatile uint32_t hes_frame_count, hes_frame_state;
static void hes_strip_worker(void *arg,wait_result_t) {
    IOService *root=static_cast<IOService *>(arg);
    OSObject *buffers[2]={};
    IOMemoryMap *maps[2]={};
    IOSleep(2000);
    hes_frame_state=2;
    if(native_legacy_gop_physical!=0xfc800000ULL || !native_legacy_gop_virtual ||
       native_legacy_gop_width!=1440 || native_legacy_gop_height!=2304 ||
       native_legacy_gop_bytes<5760ULL*2304)goto done;
    for(unsigned i=0;i<2;i++){
        hes_frame_state=3+2*i;
        buffers[i]=native_legacy_default_surface_create(root,stripW,stripH);
        if(!buffers[i])goto done;
        hes_frame_state=4+2*i;
        IOMemoryDescriptor *mem=native_legacy_surface_descriptor(buffers[i]);
        if(mem)maps[i]=mem->map(kIOMapAnywhere);
        if(!maps[i] || !maps[i]->getVirtualAddress() || maps[i]->getLength()<stripStride*stripH)goto done;
    }
    hes_frame_state=7;
    for(unsigned frame=0;frame<120;frame++){
        IOMemoryMap *src=maps[frame%2];
        auto *pixels=reinterpret_cast<uint32_t *>(src->getVirtualAddress());
        paintStrip(pixels,frame);
        __asm__ volatile("dsb sy" ::: "memory");
        if(!native_legacy_copy_pixels(reinterpret_cast<volatile void *>(native_legacy_gop_virtual+stripOffset),
            native_legacy_gop_bytes-stripOffset,5760,pixels,src->getLength(),stripStride,stripW,stripH))goto done;
        __asm__ volatile("dsb sy" ::: "memory");
        hes_frame_count=frame+1;
        IOSleep(100);
    }
    hes_frame_state=8;
done:
    for(unsigned i=0;i<2;i++){
        if(maps[i])maps[i]->release();
        if(buffers[i])buffers[i]->release();
    }
    root->release();
    thread_terminate(current_thread());
}
