#pragma once
#include "../ufs/store_transport.h"

// Like IcelandSourceStorage, serialize whole requests with root reads.
// Bind once before NativeRamBlock starts, only after live media validation.
// The board owns the binding for the entire boot. No binding = volatile Data.
struct NativeUfsStoreRun { uint64_t rel; uint32_t blocks; void *dst; };
namespace hesstore {
struct Board {
    void (*lock)();
    void (*unlock)();
    bool (*verify)(uint64_t partitionStart,uint64_t partitionEnd,
                   uint64_t dataStart,uint64_t dataEnd);
    bool (*execute)(const Command &,uint32_t,uint8_t *,const uint8_t *,Completion &);
};
struct Store {
    Board board;
    Transport<Board> transport;
    Window<Transport<Board>> window;
    bool opened=false, rejected=false;
    constexpr explicit Store(Board b):board(b),transport(board),window(transport,true){}
    Store(const Store&)=delete;
    bool valid(){
        if(!rejected && !board.verify(begin,end,first,first+blocks)) rejected=true;
        return !rejected;
    }
};
static Store *activeStore;
// HES resumes an existing store only. Its header is immutable and each
// bitmap update is one block. Reject a mixed metadata/data run as a whole.
inline bool resumeWrite(uint64_t b,uint32_t n){
    constexpr uint64_t data=blocks-pages;
    return b && n && b<blocks && n<=blocks-b && (b>=data || n==1);
}
struct Request {
    Store *s=activeStore;
    Request(){if(s) s->board.lock();}
    ~Request(){if(s) s->board.unlock();}
    bool ready() const {return s && s->opened && !s->rejected;}
};
}
extern "C" unsigned native_ufs_store_mode(void){
#ifdef HES_STORE_PROBE
    extern void hesProbeOnce();
    hesProbeOnce();
    return 0;
#else
    return hesstore::activeStore ? 2 : 0;
#endif
}
extern "C" unsigned native_ufs_store_gpt_check(void){
    hesstore::Request r;
    return r.s ? unsigned(r.s->valid()) : 0xff;
}
extern "C" int native_ufs_store_open(uint64_t n,uint64_t *base,const char **why){
    hesstore::Request r;
    if(!r.s || n!=hesstore::blocks || !r.s->valid()){
        if(why)*why=r.s?"HES Data geometry or media rejected":"volatile Data only";
        return 0;
    }
    if(base)*base=hesstore::first;
    if(why)*why="ok";
    r.s->opened=true;
    return 1;
}
extern "C" int native_ufs_store_read(uint64_t b,uint32_t n,void *p){
    hesstore::Request r;
    return r.ready() && r.s->window.read(b,n,p);
}
extern "C" int native_ufs_store_readv(const NativeUfsStoreRun *runs,uint32_t count){
    hesstore::Request r;
    if(!r.ready() || !runs || !count)return 0;
    for(uint32_t i=0;i<count;i++){
        const auto &v=runs[i];
        if(!v.dst || !v.blocks || v.rel>=hesstore::blocks || v.blocks>hesstore::blocks-v.rel)return 0;
    }
    for(uint32_t i=0;i<count;i++)
        if(!r.s->window.read(runs[i].rel,runs[i].blocks,runs[i].dst))return 0;
    return 1;
}
extern "C" int native_ufs_store_write(uint64_t b,uint32_t n,const void *p){
    hesstore::Request r;
    return r.ready() && hesstore::resumeWrite(b,n) && r.s->window.write(b,n,p);
}
extern "C" int native_ufs_store_write_cached(uint64_t b,uint32_t n,const void *p){
    hesstore::Request r;
    return r.ready() && hesstore::resumeWrite(b,n) && r.s->window.writeCached(b,n,p);
}
extern "C" int native_ufs_store_sync(void){
    hesstore::Request r;
    return r.ready() && r.s->window.sync();
}
