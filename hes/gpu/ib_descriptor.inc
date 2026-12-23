// HES has no board DRAM reader. This is a CPU view of the live job's own
// system BO. Never create a mapping, read imported surfaces or walk IB2s.
if(!native_adreno_cached_read32 && !native_adreno_dram_read32) {
    if(!m->jobs || !m->memory->system() || m->memory->imported() ||
       m->memory->quarantined())return kIOReturnUnsupported;
    auto *descriptor=m->memory->descriptor();
    if(!descriptor)return kIOReturnUnsupported;
    if(!count || count>1024 || offset>=bytes || count>(bytes-offset)/4)
        return kIOReturnBadArgument;
    const size_t length=descriptor->getLength();
    if(offset>=length || count>(length-offset)/4)return kIOReturnBadArgument;
    if(descriptor->readBytes(offset,out,4*count)==4*count)return kIOReturnSuccess;
    for(size_t k=0;k<count;++k)out[k]=0;
    return kIOReturnIOError;
}
