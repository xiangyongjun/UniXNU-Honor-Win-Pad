        // Freeze the initial pair across vblanks. A failed surface lookup
        // cannot turn an expired ring wait into permission to read pixels.
        const bool hesRetry=hesDeferredRings!=0;
        const uint64_t hesTimeout=hesRetry?hesDeferredRings:hes_wait_scanout();
        static unsigned hesCopies;
        const unsigned copyId=__atomic_add_fetch(&hesCopies,1u,__ATOMIC_RELAXED);
        const bool hesSample=copyId && copyId<=256 && (copyId<=8 || !(copyId&(copyId-1)));
        const bool hesAudit=hesSample || (copyId && copyId<=256 && hes_offline_frames());
        char hesFenceRow[96]={};
        if(hesAudit || hesTimeout) {
            uint64_t generation=0;
            uint32_t software=0;
            bool known=false;
            NativeAdrenoSurfaceFenceInfo info={};
            const uint64_t bytes=memory->getLength();
            const char *result="unwired";
            if(bytes>=4096 && !(bytes&4095) && memory->prepare()==kIOReturnSuccess) {
                auto page=[&](uint64_t offset)->uint64_t{
                    IOByteCount span=0;
                    const uint64_t pa=memory->getPhysicalSegment(offset,&span,kIOMemoryMapperNone);
                    return span>=4096 && !(pa&4095)?pa:0;
                };
                const uint64_t first=page(0),mid=page((bytes/2)&~4095ULL),last=page(bytes-4096);
                if(!first || !mid || !last)result="no-key";
                else if(!(known=hes_surface_state(first,mid,last,bytes,&info,&generation,&software)))
                    result=info.detail_state==1?"busy":"unknown";
                else if(info.flags&1)result="fallback";
                else result=(info.flags&6)?"pending":"no-match";
                memory->complete();
            }
            const bool specific=known && !(info.flags&1);
            const uint32_t a=specific?(info.flags&2?info.surf_target[0]:0):uint32_t(hesTimeout);
            const uint32_t b=specific?(info.flags&4?info.surf_target[1]:0):uint32_t(hesTimeout>>32);
            if(hesTimeout && (a || b) && !hes_retry_writer(a,b,hesRetry)){
                // Keep the last latched image. The same validated queue head
                // is reconsidered on vblank, before any read or retirement.
                hesDeferredRings=hesTimeout;
                OSSafeReleaseNULL(source);
                timedKickDeferred=true;
                armVsync();
                return;
            }
            hesDeferredRings=0;
            if(hesAudit){
            char msg[96];
            snprintf(msg,sizeof(msg),"MARK SRC %u %s f=%x target=%x/%x done=%x/%x",copyId,result,
                info.flags,info.surf_target[0],info.surf_target[1],info.ring_done[0],info.ring_done[1]);
            if(hesSample)hes_record(msg);
            if(known && hesSample){
                snprintf(msg,sizeof(msg),"MARK GEN %u epoch=%x gen=%x sub=%x hw=%x sw=%x reset=%x",
                    copyId,unsigned(generation>>32),unsigned(generation),info.global_submitted,
                    info.global_retired,software,info.recovery_epoch);
                hes_record(msg);
            }
            uint32_t irq[6]={};
            hes_adreno840_irq_diag(irq);
            snprintf(hesFenceRow,sizeof(hesFenceRow),"%s GEN %X SUB %X HW %X SW %X IRQ %X",
                result,unsigned(generation),info.global_submitted,info.global_retired,software,irq[2]);
            if(hesSample && (copyId==1 || !(copyId&(copyId-1)) || irq[2])){
                snprintf(msg,sizeof(msg),"MARK IRQ %u n=%x seen=%x fatal=%x cp=%x prot=%x mask=%x",
                    copyId,irq[0],irq[1],irq[2],irq[3],irq[4],irq[5]);
                hes_record(msg);
            }
        }
        }
