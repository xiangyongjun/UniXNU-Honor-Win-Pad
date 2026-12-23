// One non-blocking snapshot of the same job table used by the producer.
// A generation records an eligible write submission, not GPU completion.
// The high word changes on incomplete tracking, aliasing or eviction.
extern "C" bool hes_surface_state(uint64_t first,uint64_t mid,uint64_t last,uint64_t bytes,
                                  NativeAdrenoSurfaceFenceInfo *info,uint64_t *generation,uint32_t *software)
{
    if(!info || !generation || !software)return false;
    *info={};*generation=0;*software=0;
    if(!__atomic_load_n(&g.published,__ATOMIC_ACQUIRE) || !g.submit)return false;
    if(!IOLockTryLock(g.lock)){
        info->detail_state=1;
        return false;
    }
    uint32_t submitted=0,retired[2]={};
    const bool known=g.submit->surfaceFenceProgress(first,mid,last,info) &&
                     g.submit->softwareFenceStatus(&submitted,software,retired);
    if(known)*generation=g.submit->querySurfaceGen(first,mid,last,bytes);
    info->detail_state=known?2u:3u;
    IOLockUnlock(g.lock);
    return known;
}
