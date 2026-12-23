// SPDX-License-Identifier: MIT
// One boot-only test before publishing the service. The kernel scratch
// and timestamp pages are shared, so a NOP there cannot prove isolation.
extern "C" void hesGmuVmStop(const char *,unsigned,unsigned);
static IOReturn checkCpSwitch()
{
    uint32_t kit=0,image[8]={};
    auto observe=[&](unsigned n) {
        IOReturn rc=g.context->observeContext(&kit,image);
        native_adreno_cp_image[16+n]=kit;
        for(unsigned i=0;i<8;++i)native_adreno_cp_image[8*n+i]=image[i];
        return rc;
    };
    auto fail=[](const char *stage,IOReturn rc,unsigned detail=0) {
        hesGmuVmStop(stage,uint32_t(rc),detail);
        return rc;
    };
    IOReturn status=observe(0);
    if(status)return fail("BANK",status,kit);
    NativeAdrenoProcessVm *space=nullptr;
    status=g.context->createVm(&space);
    native_adreno_cp_check[0]=uint32_t(status);
    if(status)return fail("CREATE",status,native_adreno_table_switches[7]);

    // The test VM is private and has only the low shared driver buffers.
    // No CPU alias of SOP/EOP and no mapping in the kernel GPU table.
    constexpr uint32_t va=0x50000000, magic=0x5e9a8402, bytes=4096;
    static NativeAdrenoMemory proof;
    auto *vm=space->vm();
    NativeAdrenoSubmitBuffer ib{};
    ib.iova=va; ib.bytes=16;
    const char *stage="ALLOC";
    status=proof.allocate(bytes,g.output_bits,true,bytes);
    auto *words=static_cast<volatile uint32_t *>(proof.mapping());
    if(!status && !words)status=kIOReturnNotReady;
    if(!status) {
        // Same CP_MEM_WRITE encoding as the first, kernel-table test.
        words[0]=0x703d8003; words[1]=va+256; words[2]=0; words[3]=magic;
        words[64]=0;
        stage="CLEAN";
        status=proof.publishForDevice(0,bytes,true,true,NativeAdrenoPhaseWrite);
    }
    if(!status) {
        stage="MAP";
        status=vm->map(&proof,0,va,3,0,2,&ib.handle);
    }
    native_adreno_cp_check[1]=uint32_t(status);
    uint32_t fence=0;
    if(!status) {
        stage="SUBMIT";
        g.submit->nextPriority(0);
        status=g.submit->submit(vm,&ib,1,0,&fence,&g.clock);
        g.submit->nextPriority(-1);
        native_adreno_cp_check[2]=uint32_t(status);
        native_adreno_cp_check[5]=fence;
    }
    if(!status) {
        stage="WAIT";
        status=g.submit->waitAll(&g.clock,2000000);
        native_adreno_cp_check[3]=uint32_t(status);
    }
    uint64_t seen=0;
    if(!status) {
        stage="PROCESS";
        status=g.context->readTtbr0(&seen);
        if(!status && seen!=vm->ttbr0())status=kIOReturnUnsupported;
        native_adreno_cp_check[4]=uint32_t(status);
    }
    if(!status) {
        stage="ACQUIRE";
        status=proof.acquireDeviceWrites(0,bytes,NativeAdrenoPhaseComplete);
    }
    if(!status) {
        stage="WRITE";
        if(words[64]!=magic)status=kIOReturnIOError;
    }
    if(status)fail(stage,status,fence);
    // On transport/TTBR failure keep both the VM and its backing pinned.
    // Nothing is reclaimed until the default table and bank are verified.
    IOReturn rc=g.submit->forgetVm(vm,&g.clock,2000000);
    if(rc)return fail("RESTORE",rc,fence);
    rc=g.context->readTtbr0(&seen);
    if(rc || seen!=g.vm->ttbr0())return fail("KERNEL",rc?rc:kIOReturnUnsupported);
    rc=observe(1);
    if(rc)return fail("VERIFY",rc,kit);
    if(status)return status;
    rc=vm->unmap(ib.handle);
    if(rc)return fail("UNMAP",rc);
    rc=g.context->destroyVm(space);
    if(rc)return fail("DESTROY",rc);
    rc=proof.release();
    if(rc)return fail("RELEASE",rc);
    hes_record("MARK GMU private VM write verified");
    return kIOReturnSuccess;
}
