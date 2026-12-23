#include "test-store-sim.h"
static Sim media;
static bool locked, validMedia=true;
static void callbacks(){
    uint8_t a[4096]={42}, b[4096]={}, c[4096]={};
    assert(!native_ufs_store_mode() && !native_ufs_store_sync());
    Store store({[]{assert(!locked);locked=true;},[]{assert(locked);locked=false;},
        [](uint64_t lo,uint64_t hi,uint64_t start,uint64_t stop){
            assert(locked && lo==begin && hi==end && start==first && stop==end-reserve);
            return validMedia;
        },[](const Command &cmd,uint32_t n,uint8_t *dst,const uint8_t *src,Completion &reply){
            assert(locked);
            return media.execute(cmd,n,dst,src,reply);
        }});
    activeStore=&store;
    uint64_t base=0;
    assert(!native_ufs_store_write(0,1,a));
    assert(!native_ufs_store_open(blocks-1,&base,nullptr));
    assert(native_ufs_store_open(blocks,&base,nullptr) && base==first);
    constexpr uint64_t data=blocks-pages;
    for(auto write:{native_ufs_store_write,native_ufs_store_write_cached}){
        assert(!write(0,1,a) && !write(0,2,a) && !write(data-1,2,a));
        assert(!write(1,2,a) && !write(blocks-1,2,a) && !write(UINT64_MAX,1,a));
    }
    assert(media.data.empty() && media.pending.empty());
    assert(native_ufs_store_write(data,1,a));
    assert(native_ufs_store_write_cached(1,1,a) && native_ufs_store_sync());
    NativeUfsStoreRun runs[]={{data,1,b},{blocks,1,c}};
    assert(!native_ufs_store_readv(runs,2) && !b[0]);
    runs[1].rel=1;
    assert(native_ufs_store_readv(runs,2) && b[0]==42 && c[0]==42);
    validMedia=false;
    assert(!native_ufs_store_gpt_check());
    validMedia=true;
    assert(!native_ufs_store_write(data,1,a) && !locked);
    activeStore=nullptr;
}
#include "test-store-slot.inc"
int main(){
    testSlot();
    callbacks();
    assert(blocks==persist::windowBlocks(pages));
    Command cmd;
    for(unsigned n=1;n<=8;n++) for(bool write:{true,false}) {
        const uint64_t lba=end-reserve-n;
        assert(cmd.build(lba,n,write));
        const auto *p=cmd.bytes;
        assert(p[0]==1 && p[1]==(write?32:64) && p[2]==0 && p[3]==0);
        assert(p[14]*256u+p[15]==4096*n && p[16]==(write?42:40));
        assert(p[17]==(write?8:0) && p[24]==n);
        assert((((p[18]*256u+p[19])*256u+p[20])*256u+p[21])==lba);
        assert(!cmd.build(lba+1,n,write));
        for(auto byte:cmd.bytes) assert(!byte);
    }
    assert(!cmd.build(begin,1,true) && !cmd.build(first,9,true));
    assert(!cmd.build(first,0,true) && !cmd.build(UINT64_MAX,1,true));
    {
        Sim cache;
        Transport<Sim> t(cache);
        Window<Transport<Sim>> rw(t,true), locked(t);
        std::vector<uint8_t> buf(9*4096,17);
        assert(!locked.writeCached(0,1,buf.data()));
        assert(!rw.writeCached(blocks-8,9,buf.data()) && cache.pending.empty());
        assert(rw.writeCached(0,9,buf.data()) && cache.pending.size()==9);
        cache.pending.clear(); // simulated power loss before flush
        assert(cache.data.empty());
        assert(rw.writeCached(0,9,buf.data()) && rw.sync());
        assert(cache.data.size()==9 && cache.data.at(first+8)[4095]==17);
        cache.failSync=true;
        buf[0]=23;
        assert(rw.writeCached(0,1,buf.data()) && !rw.sync());
        assert(!rw.writeCached(1,1,buf.data()) && cache.data.at(first)[0]==17);
    }
    Sim disk;
    Completion response{};
    assert(!response.good());
    response.ocs=0;
    response.response[0]=0x21;
    assert(response.good());
    for(unsigned i:{0,1,2,3,6,7,8,10,11,12,13,14,15}){
        response.response[i]^=1; assert(!response.good()); response.response[i]^=1;
    }
    Transport<Sim> transport(disk);
    Window<Transport<Sim>> w(transport,true);
    uint8_t seed[32]={1}, page[4096]={42};
    std::vector<uint8_t> bits(persist::bitmapBlocks(pages)*4096);
    persist::Overlay o;
    assert(!w.write(UINT64_MAX,1,page) && !w.write(blocks-1,2,page));
    assert(!w.write(0,0,page) && !w.read(blocks,1,page));
    assert(o.open(w,pages,seed,false,bits.data())==persist::Open::Kept && !disk.writes);
    assert(o.open(w,pages,seed,false,bits.data(),true)==persist::Open::Fresh);
    assert(o.writePage(w,0,page) && o.writePage(w,pages-1,page));
    assert(disk.data.at(end-reserve-1)[0]==42);
    disk.failAt=disk.writes+1;
    assert(!o.writePage(w,1,page) && !w.write(0,1,page) && !w.sync());
    assert(disk.flushes==2);
    Window<Transport<Sim>> ro(transport);
    persist::Overlay restored;
    assert(!ro.write(0,1,page));
    assert(restored.open(ro,pages,seed,true,bits.data())==persist::Open::Resumed);
    assert(restored.present==2 && !restored.has(1));
    unsigned seen=0;
    auto verify=[&](uint64_t i,const uint8_t *p){
        ++seen; return (i==0 || i==pages-1) && !memcmp(p,page,4096);
    };
    uint8_t scratch[4096];
    assert(restored.forEachPresent(ro,verify,scratch,1) && seen==2);
    printf("Simulated 16 GiB Data, LBA [%llu,%llu), replay and fail-stop passed\n",first,end-reserve);
}
